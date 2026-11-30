#include "app/graphics/vulkan/vulkan_context.h"
#include "app/platform/x11_platform/xlib_platform.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace {

using gargantua::graphics::VulkanContext;
using gargantua::platform::Event;
using gargantua::platform::EventType;
using gargantua::platform::XlibPlatform;

constexpr std::uint64_t kAcquireTimeoutNs = 10'000'000'000ULL;

struct Options {
    unsigned int seconds = 0;
    std::string output_name;
    bool help = false;
};

void printUsage(const char* executable) {
    std::cout << "Usage: " << executable << " --seconds 1..30 [--output XRANDR_OUTPUT]\n"
                 "Creates a temporary X11 desktop window and presents one Vulkan swapchain frame.\n"
                 "The frame is a solid purple test color; the window closes automatically.\n"
                 "Use only in an X11 session. The window covers the selected output while running.\n";
}

bool parseOptions(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--help" || argument == "-h") {
            options.help = true;
            return true;
        }
        if (argument == "--seconds") {
            if (++i >= argc) {
                std::cerr << "Missing value for --seconds.\n";
                return false;
            }
            const std::string value = argv[i];
            unsigned int seconds = 0;
            const auto result = std::from_chars(value.data(), value.data() + value.size(), seconds);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
                seconds < 1 || seconds > 30) {
                std::cerr << "--seconds must be an integer from 1 through 30.\n";
                return false;
            }
            options.seconds = seconds;
            continue;
        }
        if (argument == "--output") {
            if (++i >= argc || argv[i][0] == '\0') {
                std::cerr << "Missing value for --output.\n";
                return false;
            }
            options.output_name = argv[i];
            continue;
        }
        std::cerr << "Unknown argument: " << argument << '\n';
        return false;
    }

    if (options.seconds == 0) {
        std::cerr << "An explicit --seconds value is required.\n";
        return false;
    }
    return true;
}

std::string vkResultText(const char* operation, VkResult result) {
    return std::string(operation) + " failed with VkResult " +
           std::to_string(static_cast<int>(result)) + ".";
}

const char* formatName(VkFormat format) {
    switch (format) {
        case VK_FORMAT_B8G8R8A8_UNORM: return "B8G8R8A8_UNORM";
        case VK_FORMAT_R8G8B8A8_UNORM: return "R8G8B8A8_UNORM";
        case VK_FORMAT_B8G8R8A8_SRGB: return "B8G8R8A8_SRGB";
        case VK_FORMAT_R8G8B8A8_SRGB: return "R8G8B8A8_SRGB";
        default: return "other";
    }
}

VkCompositeAlphaFlagBitsKHR chooseCompositeAlpha(VkCompositeAlphaFlagsKHR supported) {
    constexpr std::array<VkCompositeAlphaFlagBitsKHR, 4> preferences{
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
        VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
        VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
    };
    for (const auto candidate : preferences) {
        if ((supported & candidate) != 0) return candidate;
    }
    return static_cast<VkCompositeAlphaFlagBitsKHR>(0);
}

class PresentSmoke {
   public:
    explicit PresentSmoke(VulkanContext& context) : context_(context) {}
    ~PresentSmoke() { shutdown(); }

    PresentSmoke(const PresentSmoke&) = delete;
    PresentSmoke& operator=(const PresentSmoke&) = delete;

    bool initialize(std::uint32_t output_width, std::uint32_t output_height, std::string& error) {
        error.clear();
        if (swapchain_ != VK_NULL_HANDLE) {
            error = "PresentSmoke is already initialized.";
            return false;
        }

        const auto& capabilities = context_.surfaceCapabilities();
        if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0) {
            error = "The Xlib surface does not support VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT.";
            return false;
        }
        if (context_.surfaceFormats().empty()) {
            error = "The Xlib surface reported no formats.";
            return false;
        }
        if (std::find(context_.presentModes().begin(), context_.presentModes().end(),
                      VK_PRESENT_MODE_FIFO_KHR) == context_.presentModes().end()) {
            error = "The Xlib surface does not report the required FIFO present mode.";
            return false;
        }

        if (!createSwapchain(output_width, output_height, error) ||
            !createImageViews(error) || !createRenderPass(error) ||
            !createFramebuffers(error) || !createCommandResources(error) ||
            !createSynchronization(error)) {
            shutdown();
            return false;
        }
        return true;
    }

    bool presentOneFrame(std::string& error) {
        error.clear();
        if (swapchain_ == VK_NULL_HANDLE || command_buffer_ == VK_NULL_HANDLE) {
            error = "PresentSmoke is not initialized.";
            return false;
        }

        std::uint32_t image_index = 0;
        VkResult result = vkAcquireNextImageKHR(context_.device(), swapchain_, kAcquireTimeoutNs,
                                                 image_available_, VK_NULL_HANDLE, &image_index);
        const bool acquire_suboptimal = result == VK_SUBOPTIMAL_KHR;
        if (result != VK_SUCCESS && !acquire_suboptimal) {
            error = vkResultText("vkAcquireNextImageKHR", result);
            return false;
        }
        if (image_index >= framebuffers_.size()) {
            error = "vkAcquireNextImageKHR returned an out-of-range swapchain image index.";
            return false;
        }

        result = vkResetCommandBuffer(command_buffer_, 0);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkResetCommandBuffer", result);
            return false;
        }

        VkCommandBufferBeginInfo begin_info{};
        begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        result = vkBeginCommandBuffer(command_buffer_, &begin_info);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkBeginCommandBuffer", result);
            return false;
        }

        VkClearValue clear{};
        clear.color.float32[0] = 0.20f;
        clear.color.float32[1] = 0.015f;
        clear.color.float32[2] = 0.32f;
        clear.color.float32[3] = 1.0f;

        VkRenderPassBeginInfo render_begin{};
        render_begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        render_begin.renderPass = render_pass_;
        render_begin.framebuffer = framebuffers_[image_index];
        render_begin.renderArea.offset = {0, 0};
        render_begin.renderArea.extent = extent_;
        render_begin.clearValueCount = 1;
        render_begin.pClearValues = &clear;

        vkCmdBeginRenderPass(command_buffer_, &render_begin, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdEndRenderPass(command_buffer_);

        result = vkEndCommandBuffer(command_buffer_);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkEndCommandBuffer", result);
            return false;
        }

        const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &image_available_;
        submit.pWaitDstStageMask = &wait_stage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &command_buffer_;
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &render_finished_;

        result = vkQueueSubmit(context_.graphicsQueue(), 1, &submit, VK_NULL_HANDLE);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkQueueSubmit", result);
            return false;
        }
        submission_pending_ = true;

        VkPresentInfoKHR present{};
        present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &render_finished_;
        present.swapchainCount = 1;
        present.pSwapchains = &swapchain_;
        present.pImageIndices = &image_index;

        result = vkQueuePresentKHR(context_.presentQueue(), &present);
        const bool present_suboptimal = result == VK_SUBOPTIMAL_KHR;
        const bool present_queued = result == VK_SUCCESS || present_suboptimal;

        // This is a one-shot diagnostic, not a frame loop. Drain both queues once
        // before reporting success or allowing swapchain resources to be destroyed.
        const VkResult present_idle = vkQueueWaitIdle(context_.presentQueue());
        const VkResult graphics_idle =
            context_.graphicsQueue() == context_.presentQueue()
                ? VK_SUCCESS
                : vkQueueWaitIdle(context_.graphicsQueue());
        submission_pending_ = false;

        if (result != VK_SUCCESS && !present_suboptimal) {
            error = vkResultText("vkQueuePresentKHR", result);
            return false;
        }
        if (present_idle != VK_SUCCESS) {
            error = vkResultText("vkQueueWaitIdle(present)", present_idle);
            return false;
        }
        if (graphics_idle != VK_SUCCESS) {
            error = vkResultText("vkQueueWaitIdle(graphics)", graphics_idle);
            return false;
        }

        std::cout << "[OK]   vkAcquireNextImageKHR returned image " << image_index << '\n';
        std::cout << "[OK]   vkQueueSubmit completed the clear render pass\n";
        std::cout << (present_queued ? "[OK]   " : "[FAIL] ")
                  << "vkQueuePresentKHR returned "
                  << (present_suboptimal ? "VK_SUBOPTIMAL_KHR" : "VK_SUCCESS") << '\n';
        if (acquire_suboptimal) {
            std::cout << "[WARN] Swapchain acquisition was suboptimal; resize/recreation is not part of this smoke test.\n";
        }
        if (present_suboptimal) {
            std::cout << "[WARN] Presentation was suboptimal; resize/recreation is not part of this smoke test.\n";
        }
        return true;
    }

    void shutdown() noexcept {
        if (context_.device() != VK_NULL_HANDLE &&
            (swapchain_ != VK_NULL_HANDLE || command_pool_ != VK_NULL_HANDLE ||
             image_available_ != VK_NULL_HANDLE || render_finished_ != VK_NULL_HANDLE)) {
            (void)vkDeviceWaitIdle(context_.device());
        }

        if (context_.device() != VK_NULL_HANDLE) {
            if (image_available_ != VK_NULL_HANDLE) {
                vkDestroySemaphore(context_.device(), image_available_, nullptr);
            }
            if (render_finished_ != VK_NULL_HANDLE) {
                vkDestroySemaphore(context_.device(), render_finished_, nullptr);
            }
            if (command_pool_ != VK_NULL_HANDLE) {
                vkDestroyCommandPool(context_.device(), command_pool_, nullptr);
            }
            for (VkFramebuffer framebuffer : framebuffers_) {
                if (framebuffer != VK_NULL_HANDLE) {
                    vkDestroyFramebuffer(context_.device(), framebuffer, nullptr);
                }
            }
            if (render_pass_ != VK_NULL_HANDLE) {
                vkDestroyRenderPass(context_.device(), render_pass_, nullptr);
            }
            for (VkImageView view : image_views_) {
                if (view != VK_NULL_HANDLE) {
                    vkDestroyImageView(context_.device(), view, nullptr);
                }
            }
            if (swapchain_ != VK_NULL_HANDLE) {
                vkDestroySwapchainKHR(context_.device(), swapchain_, nullptr);
            }
        }

        image_available_ = VK_NULL_HANDLE;
        render_finished_ = VK_NULL_HANDLE;
        command_pool_ = VK_NULL_HANDLE;
        command_buffer_ = VK_NULL_HANDLE;
        framebuffers_.clear();
        image_views_.clear();
        swapchain_images_.clear();
        render_pass_ = VK_NULL_HANDLE;
        swapchain_ = VK_NULL_HANDLE;
        extent_ = {};
        submission_pending_ = false;
    }

    VkExtent2D extent() const noexcept { return extent_; }
    VkFormat format() const noexcept { return surface_format_.format; }
    std::uint32_t imageCount() const noexcept { return static_cast<std::uint32_t>(swapchain_images_.size()); }

   private:
    bool createSwapchain(std::uint32_t output_width, std::uint32_t output_height, std::string& error) {
        const auto& capabilities = context_.surfaceCapabilities();
        const auto& formats = context_.surfaceFormats();

        const std::array<VkFormat, 4> preferred_formats{
            VK_FORMAT_B8G8R8A8_UNORM,
            VK_FORMAT_R8G8B8A8_UNORM,
            VK_FORMAT_B8G8R8A8_SRGB,
            VK_FORMAT_R8G8B8A8_SRGB,
        };

        bool selected = false;
        for (VkFormat preferred : preferred_formats) {
            const auto found = std::find_if(formats.begin(), formats.end(), [preferred](const auto& candidate) {
                return candidate.format == preferred &&
                       candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
            });
            if (found != formats.end()) {
                surface_format_ = *found;
                selected = true;
                break;
            }
        }
        if (!selected) {
            surface_format_ = formats.front();
            if (surface_format_.format == VK_FORMAT_UNDEFINED) {
                surface_format_.format = VK_FORMAT_B8G8R8A8_UNORM;
            }
        }

        if (capabilities.currentExtent.width != std::numeric_limits<std::uint32_t>::max()) {
            extent_ = capabilities.currentExtent;
        } else {
            extent_.width = std::clamp(output_width, capabilities.minImageExtent.width,
                                       capabilities.maxImageExtent.width);
            extent_.height = std::clamp(output_height, capabilities.minImageExtent.height,
                                        capabilities.maxImageExtent.height);
        }
        if (extent_.width == 0 || extent_.height == 0) {
            error = "The Xlib surface has a zero-sized extent; it may be minimized.";
            return false;
        }

        std::uint32_t image_count = capabilities.minImageCount + 1;
        if (capabilities.maxImageCount > 0 && image_count > capabilities.maxImageCount) {
            image_count = capabilities.maxImageCount;
        }
        if (image_count < capabilities.minImageCount) {
            error = "The Xlib surface returned an invalid swapchain image-count range.";
            return false;
        }

        const VkCompositeAlphaFlagBitsKHR composite_alpha =
            chooseCompositeAlpha(capabilities.supportedCompositeAlpha);
        if (composite_alpha == 0) {
            error = "The Xlib surface reported no supported composite-alpha mode.";
            return false;
        }

        const std::array<VkPresentModeKHR, 1> present_modes{VK_PRESENT_MODE_FIFO_KHR};
        const std::uint32_t queue_families[] = {
            context_.graphicsQueueFamilyIndex(),
            context_.presentQueueFamilyIndex(),
        };

        VkSwapchainCreateInfoKHR create_info{};
        create_info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        create_info.surface = context_.surface();
        create_info.minImageCount = image_count;
        create_info.imageFormat = surface_format_.format;
        create_info.imageColorSpace = surface_format_.colorSpace;
        create_info.imageExtent = extent_;
        create_info.imageArrayLayers = 1;
        create_info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        if (queue_families[0] != queue_families[1]) {
            create_info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            create_info.queueFamilyIndexCount = 2;
            create_info.pQueueFamilyIndices = queue_families;
        } else {
            create_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        }
        create_info.preTransform = capabilities.currentTransform;
        create_info.compositeAlpha = composite_alpha;
        create_info.presentMode = present_modes.front();
        create_info.clipped = VK_TRUE;
        create_info.oldSwapchain = VK_NULL_HANDLE;

        const VkResult result =
            vkCreateSwapchainKHR(context_.device(), &create_info, nullptr, &swapchain_);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateSwapchainKHR", result);
            return false;
        }

        std::uint32_t actual_count = 0;
        VkResult query_result =
            vkGetSwapchainImagesKHR(context_.device(), swapchain_, &actual_count, nullptr);
        if (query_result != VK_SUCCESS || actual_count == 0) {
            error = vkResultText("vkGetSwapchainImagesKHR(count)", query_result);
            return false;
        }
        swapchain_images_.resize(actual_count);
        query_result =
            vkGetSwapchainImagesKHR(context_.device(), swapchain_, &actual_count, swapchain_images_.data());
        if (query_result != VK_SUCCESS || actual_count == 0) {
            error = vkResultText("vkGetSwapchainImagesKHR(images)", query_result);
            return false;
        }
        swapchain_images_.resize(actual_count);

        std::cout << "Swapchain extent: " << extent_.width << 'x' << extent_.height << '\n';
        std::cout << "Swapchain format: " << formatName(surface_format_.format)
                  << " (" << static_cast<int>(surface_format_.format) << ")\n";
        std::cout << "Present mode: FIFO\n";
        std::cout << "Swapchain images: " << swapchain_images_.size() << '\n';
        return true;
    }

    bool createImageViews(std::string& error) {
        image_views_.reserve(swapchain_images_.size());
        for (VkImage image : swapchain_images_) {
            VkImageViewCreateInfo create_info{};
            create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            create_info.image = image;
            create_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
            create_info.format = surface_format_.format;
            create_info.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
            create_info.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
            create_info.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
            create_info.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
            create_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            create_info.subresourceRange.baseMipLevel = 0;
            create_info.subresourceRange.levelCount = 1;
            create_info.subresourceRange.baseArrayLayer = 0;
            create_info.subresourceRange.layerCount = 1;

            VkImageView view = VK_NULL_HANDLE;
            const VkResult result = vkCreateImageView(context_.device(), &create_info, nullptr, &view);
            if (result != VK_SUCCESS) {
                error = vkResultText("vkCreateImageView", result);
                return false;
            }
            image_views_.push_back(view);
        }
        return true;
    }

    bool createRenderPass(std::string& error) {
        VkAttachmentDescription color_attachment{};
        color_attachment.format = surface_format_.format;
        color_attachment.samples = VK_SAMPLE_COUNT_1_BIT;
        color_attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        color_attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        color_attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        color_attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        color_attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        color_attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentReference color_reference{};
        color_reference.attachment = 0;
        color_reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &color_reference;

        std::array<VkSubpassDependency, 2> dependencies{};
        dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
        dependencies[0].dstSubpass = 0;
        dependencies[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        dependencies[1].srcSubpass = 0;
        dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
        dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependencies[1].dstStageMask = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
        dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo create_info{};
        create_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        create_info.attachmentCount = 1;
        create_info.pAttachments = &color_attachment;
        create_info.subpassCount = 1;
        create_info.pSubpasses = &subpass;
        create_info.dependencyCount = static_cast<std::uint32_t>(dependencies.size());
        create_info.pDependencies = dependencies.data();

        const VkResult result = vkCreateRenderPass(context_.device(), &create_info, nullptr, &render_pass_);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateRenderPass", result);
            return false;
        }
        return true;
    }

    bool createFramebuffers(std::string& error) {
        framebuffers_.reserve(image_views_.size());
        for (VkImageView view : image_views_) {
            VkFramebufferCreateInfo create_info{};
            create_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            create_info.renderPass = render_pass_;
            create_info.attachmentCount = 1;
            create_info.pAttachments = &view;
            create_info.width = extent_.width;
            create_info.height = extent_.height;
            create_info.layers = 1;

            VkFramebuffer framebuffer = VK_NULL_HANDLE;
            const VkResult result =
                vkCreateFramebuffer(context_.device(), &create_info, nullptr, &framebuffer);
            if (result != VK_SUCCESS) {
                error = vkResultText("vkCreateFramebuffer", result);
                return false;
            }
            framebuffers_.push_back(framebuffer);
        }
        return true;
    }

    bool createCommandResources(std::string& error) {
        VkCommandPoolCreateInfo pool_info{};
        pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pool_info.queueFamilyIndex = context_.graphicsQueueFamilyIndex();

        VkResult result = vkCreateCommandPool(context_.device(), &pool_info, nullptr, &command_pool_);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateCommandPool", result);
            return false;
        }

        VkCommandBufferAllocateInfo allocate_info{};
        allocate_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocate_info.commandPool = command_pool_;
        allocate_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocate_info.commandBufferCount = 1;
        result = vkAllocateCommandBuffers(context_.device(), &allocate_info, &command_buffer_);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkAllocateCommandBuffers", result);
            return false;
        }
        return true;
    }

    bool createSynchronization(std::string& error) {
        VkSemaphoreCreateInfo semaphore_info{};
        semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkResult result =
            vkCreateSemaphore(context_.device(), &semaphore_info, nullptr, &image_available_);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateSemaphore(imageAvailable)", result);
            return false;
        }
        result = vkCreateSemaphore(context_.device(), &semaphore_info, nullptr, &render_finished_);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateSemaphore(renderFinished)", result);
            return false;
        }
        return true;
    }

    VulkanContext& context_;
    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    VkSurfaceFormatKHR surface_format_{VK_FORMAT_UNDEFINED, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
    VkExtent2D extent_{};
    std::vector<VkImage> swapchain_images_;
    std::vector<VkImageView> image_views_;
    VkRenderPass render_pass_ = VK_NULL_HANDLE;
    std::vector<VkFramebuffer> framebuffers_;
    VkCommandPool command_pool_ = VK_NULL_HANDLE;
    VkCommandBuffer command_buffer_ = VK_NULL_HANDLE;
    VkSemaphore image_available_ = VK_NULL_HANDLE;
    VkSemaphore render_finished_ = VK_NULL_HANDLE;
    bool submission_pending_ = false;
};

}  // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parseOptions(argc, argv, options)) {
        printUsage(argv[0]);
        return 2;
    }
    if (options.help) {
        printUsage(argv[0]);
        return 0;
    }

    XlibPlatform platform;
    XlibPlatform::Config platform_config;
    platform_config.output_name = options.output_name;
    platform_config.window_title = "GARGANTUA-Delta9 Vulkan PRESENT smoke test (purple frame)";

    std::string error;
    if (!platform.initialize(platform_config, error)) {
        std::cerr << "[FAIL] XlibPlatform::initialize: " << error << '\n';
        return 1;
    }

    VulkanContext vulkan;
    VulkanContext::Config vulkan_config;
    vulkan_config.enable_validation = true;
    if (!vulkan.initialize(platform.display(), platform.window(), vulkan_config, error)) {
        std::cerr << "[FAIL] VulkanContext::initialize: " << error << '\n';
        vulkan.shutdown();
        platform.shutdown();
        return 1;
    }

    PresentSmoke present(vulkan);
    if (!present.initialize(static_cast<std::uint32_t>(platform.output().width),
                            static_cast<std::uint32_t>(platform.output().height), error)) {
        std::cerr << "[FAIL] Swapchain initialization: " << error << '\n';
        present.shutdown();
        vulkan.shutdown();
        platform.shutdown();
        return 1;
    }

    const auto& properties = vulkan.physicalDeviceProperties();
    std::cout << "X11 display: " << DisplayString(platform.display()) << '\n';
    std::cout << "Selected output: " << platform.output().name << " at "
              << platform.output().x << ',' << platform.output().y << ' '
              << platform.output().width << 'x' << platform.output().height << '\n';
    std::cout << "Vulkan device: " << properties.deviceName << '\n';
    std::cout << "Device API version: " << VK_VERSION_MAJOR(properties.apiVersion) << '.'
              << VK_VERSION_MINOR(properties.apiVersion) << '.'
              << VK_VERSION_PATCH(properties.apiVersion) << '\n';
    std::cout << "Graphics queue family: " << vulkan.graphicsQueueFamilyIndex() << '\n';
    std::cout << "Present queue family: " << vulkan.presentQueueFamilyIndex() << '\n';
    if (vulkan.validationEnabled()) {
        std::cout << "[OK]   VK_LAYER_KHRONOS_validation enabled\n";
    } else {
        std::cout << "[INFO] VK_LAYER_KHRONOS_validation unavailable or disabled\n";
    }

    if (!present.presentOneFrame(error)) {
        std::cerr << "[FAIL] First swapchain frame: " << error << '\n';
        present.shutdown();
        vulkan.shutdown();
        platform.shutdown();
        return 1;
    }

    std::cout << "[OK]   First swapchain frame presented successfully.\n";
    std::cout << "Expected visible test color: dark purple (linear clear 0.20, 0.015, 0.32).\n";
    std::cout << "The frame will remain on screen for up to " << options.seconds
              << " second(s), then the window will close automatically.\n";

    const auto stop_at = std::chrono::steady_clock::now() + std::chrono::seconds(options.seconds);
    bool output_unavailable = false;
    bool output_changed = false;
    while (std::chrono::steady_clock::now() < stop_at && !platform.closeRequested()) {
        Event event;
        while (platform.pollEvent(event)) {
            if (event.type == EventType::OutputUnavailable) {
                output_unavailable = true;
                std::cerr << "[FAIL] Selected output disappeared: " << platform.lastError() << '\n';
                break;
            }
            if (event.type == EventType::OutputChanged) {
                output_changed = true;
                std::cerr << "[WARN] Output geometry changed while the one-shot swapchain was active.\n";
                break;
            }
        }
        if (platform.closeRequested() || output_unavailable || output_changed) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }

    present.shutdown();
    vulkan.shutdown();
    platform.shutdown();

    if (output_unavailable) return 1;
    std::cout << "Vulkan swapchain present smoke test: passed.\n";
    return 0;
}
