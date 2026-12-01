#include "app/graphics/vulkan/vulkan_presenter.h"
#include "app/graphics/vulkan/vulkan_scene_render_targets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <utility>

namespace gargantua::graphics {
namespace {

constexpr std::array<VkFormat, 4> kPreferredFormats{
    VK_FORMAT_B8G8R8A8_UNORM,
    VK_FORMAT_R8G8B8A8_UNORM,
    VK_FORMAT_B8G8R8A8_SRGB,
    VK_FORMAT_R8G8B8A8_SRGB,
};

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

bool querySurfaceSupport(VkPhysicalDevice physical_device, VkSurfaceKHR surface,
                         VkSurfaceCapabilitiesKHR& capabilities,
                         std::vector<VkSurfaceFormatKHR>& formats,
                         std::vector<VkPresentModeKHR>& present_modes,
                         std::string& error) {
    VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical_device, surface, &capabilities);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkGetPhysicalDeviceSurfaceCapabilitiesKHR", result);
        return false;
    }

    std::uint32_t format_count = 0;
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count, nullptr);
    if (result != VK_SUCCESS || format_count == 0) {
        error = result == VK_SUCCESS ? "The Vulkan surface reports no formats."
                                     : vkResultText("vkGetPhysicalDeviceSurfaceFormatsKHR(count)", result);
        return false;
    }
    formats.resize(format_count);
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count, formats.data());
    if (result != VK_SUCCESS && result != VK_INCOMPLETE) {
        error = vkResultText("vkGetPhysicalDeviceSurfaceFormatsKHR(values)", result);
        return false;
    }
    formats.resize(format_count);
    if (formats.empty()) {
        error = "The Vulkan surface format list became empty.";
        return false;
    }

    std::uint32_t mode_count = 0;
    result = vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &mode_count, nullptr);
    if (result != VK_SUCCESS || mode_count == 0) {
        error = result == VK_SUCCESS ? "The Vulkan surface reports no present modes."
                                     : vkResultText("vkGetPhysicalDeviceSurfacePresentModesKHR(count)", result);
        return false;
    }
    present_modes.resize(mode_count);
    result = vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &mode_count,
                                                        present_modes.data());
    if (result != VK_SUCCESS && result != VK_INCOMPLETE) {
        error = vkResultText("vkGetPhysicalDeviceSurfacePresentModesKHR(values)", result);
        return false;
    }
    present_modes.resize(mode_count);
    return true;
}

bool chooseSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& formats,
                         VkSurfaceFormatKHR& selected, std::string& error) {
    if (formats.empty()) {
        error = "Cannot choose a format from an empty surface format list.";
        return false;
    }

    for (VkFormat preferred : kPreferredFormats) {
        const auto found = std::find_if(formats.begin(), formats.end(), [preferred](const auto& candidate) {
            return candidate.format == preferred &&
                   candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        });
        if (found != formats.end()) {
            selected = *found;
            return true;
        }
    }

    selected = formats.front();
    if (selected.format == VK_FORMAT_UNDEFINED) {
        selected.format = VK_FORMAT_B8G8R8A8_UNORM;
        selected.colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    }
    return true;
}

}  // namespace

VulkanPresenter::~VulkanPresenter() { shutdown(); }

bool VulkanPresenter::initialize(VulkanContext& context, std::uint32_t width, std::uint32_t height,
                                 std::string& error, bool enable_gpu_timestamps) {
    error.clear();
    if (initialized_) {
        error = "VulkanPresenter is already initialized.";
        return false;
    }
    if (!context.initialized()) {
        error = "VulkanPresenter requires an initialized VulkanContext.";
        return false;
    }

    context_ = &context;
    gpu_timestamps_enabled_ = enable_gpu_timestamps &&
        context.graphicsTimestampValidBits() > 0U &&
        context.physicalDeviceProperties().limits.timestampPeriod > 0.0F;
    if (enable_gpu_timestamps && !gpu_timestamps_enabled_) {
        std::cout << "[Vulkan][INFO] GPU timestamps unavailable on the selected graphics queue.\\n";
    }
    if (!createFrameResources(error)) {
        shutdown();
        return false;
    }
    initialized_ = true;
    notifyResize("initial creation");
    if (width == 0 || height == 0) {
        paused_ = true;
        return true;
    }
    if (!recreateSwapchain(width, height, error)) {
        shutdown();
        return false;
    }
    return true;
}

bool VulkanPresenter::createFrameResources(std::string& error) {
    VkCommandPoolCreateInfo pool_info{};
    pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool_info.queueFamilyIndex = context_->graphicsQueueFamilyIndex();

    VkResult result = vkCreateCommandPool(context_->device(), &pool_info, nullptr, &command_pool_);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkCreateCommandPool", result);
        return false;
    }

    std::array<VkCommandBuffer, kFramesInFlight> command_buffers{};
    VkCommandBufferAllocateInfo allocate_info{};
    allocate_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocate_info.commandPool = command_pool_;
    allocate_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocate_info.commandBufferCount = kFramesInFlight;
    result = vkAllocateCommandBuffers(context_->device(), &allocate_info, command_buffers.data());
    if (result != VK_SUCCESS) {
        error = vkResultText("vkAllocateCommandBuffers", result);
        return false;
    }

    VkSemaphoreCreateInfo semaphore_info{};
    semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fence_info{};
    fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (std::uint32_t i = 0; i < kFramesInFlight; ++i) {
        frames_[i].command_buffer = command_buffers[i];
        result = vkCreateSemaphore(context_->device(), &semaphore_info, nullptr,
                                   &frames_[i].image_available);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateSemaphore(imageAvailable)", result);
            return false;
        }
        result = vkCreateFence(context_->device(), &fence_info, nullptr, &frames_[i].in_flight);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateFence(frameInFlight)", result);
            return false;
        }
        if (gpu_timestamps_enabled_) {
            VkQueryPoolCreateInfo query_info{};
            query_info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
            query_info.queryType = VK_QUERY_TYPE_TIMESTAMP;
            query_info.queryCount = 4;
            result = vkCreateQueryPool(context_->device(), &query_info, nullptr,
                                       &frames_[i].timestamp_pool);
            if (result != VK_SUCCESS) {
                error = vkResultText("vkCreateQueryPool(frame timestamps)", result);
                return false;
            }
        }
    }
    return true;
}

bool VulkanPresenter::collectGpuTimestamps(FrameSlot& frame, std::string& error) {
    error.clear();
    if (!frame.timestamp_pending) return true;
    if (!gpu_timestamps_enabled_ || frame.timestamp_pool == VK_NULL_HANDLE ||
        context_ == nullptr || context_->graphicsTimestampValidBits() == 0U) {
        error = "A pending GPU timestamp slot has no valid query pool or queue support.";
        return false;
    }

    std::array<std::uint64_t, 4> ticks{};
    const VkResult result = vkGetQueryPoolResults(
        context_->device(), frame.timestamp_pool, 0, 4, sizeof(ticks), ticks.data(),
        sizeof(std::uint64_t), VK_QUERY_RESULT_64_BIT);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkGetQueryPoolResults(frame timestamps)", result);
        return false;
    }

    const std::uint32_t valid_bits = context_->graphicsTimestampValidBits();
    const std::uint64_t mask = valid_bits >= 64U
        ? std::numeric_limits<std::uint64_t>::max()
        : ((std::uint64_t{1} << valid_bits) - 1U);
    const std::uint64_t scene_ticks = (ticks[1] - ticks[0]) & mask;
    const std::uint64_t post_ticks = (ticks[3] - ticks[2]) & mask;
    const double period_ns = context_->physicalDeviceProperties().limits.timestampPeriod;
    const double scene_ms = static_cast<double>(scene_ticks) * period_ns / 1.0e6;
    const double post_ms = static_cast<double>(post_ticks) * period_ns / 1.0e6;
    if (!std::isfinite(scene_ms) || !std::isfinite(post_ms) ||
        scene_ms < 0.0 || post_ms < 0.0) {
        error = "GPU timestamp conversion produced a non-finite or negative duration.";
        return false;
    }

    gpu_timestamp_samples_.push_back(GpuTimestampSample{frame.timestamp_frame,
                                                         scene_ms, post_ms});
    frame.timestamp_pending = false;
    return true;
}

bool VulkanPresenter::drainGpuTimestampSamples(
    std::vector<GpuTimestampSample>& samples, std::string& error) {
    error.clear();
    samples.clear();
    if (!gpu_timestamps_enabled_) return true;
    for (auto& frame : frames_) {
        if (!frame.timestamp_pending) continue;
        const VkResult result = vkWaitForFences(
            context_->device(), 1, &frame.in_flight, VK_TRUE,
            std::numeric_limits<std::uint64_t>::max());
        if (result != VK_SUCCESS) {
            error = vkResultText("vkWaitForFences(final timestamp drain)", result);
            return false;
        }
        if (!collectGpuTimestamps(frame, error)) return false;
    }
    samples = gpu_timestamp_samples_;
    return true;
}

void VulkanPresenter::notifyResize(const char* reason) noexcept {
    swapchain_dirty_ = true;
    resize_reason_ = reason == nullptr ? "surface changed" : reason;
}

bool VulkanPresenter::setDiagnosticPipeline(
    VkPipeline pipeline, VkPipelineLayout pipeline_layout,
    const std::array<VkDescriptorSet, kFramesInFlight>& descriptor_sets,
    std::string& error) {
    error.clear();
    if (!initialized_ || context_ == nullptr || render_pass_ == VK_NULL_HANDLE) {
        error = "A diagnostic pipeline can only be attached to an initialized presenter.";
        return false;
    }
    if (pipeline == VK_NULL_HANDLE || pipeline_layout == VK_NULL_HANDLE) {
        error = "A diagnostic pipeline and pipeline layout must both be valid.";
        return false;
    }
    for (VkDescriptorSet descriptor_set : descriptor_sets) {
        if (descriptor_set == VK_NULL_HANDLE) {
            error = "Every diagnostic frame slot must provide a valid descriptor set.";
            return false;
        }
    }

    clearDiagnosticPipeline();
    diagnostic_pipeline_ = pipeline;
    diagnostic_pipeline_layout_ = pipeline_layout;
    diagnostic_descriptor_sets_ = descriptor_sets;
    diagnostic_pipeline_format_ = surface_format_;
    return true;
}

bool VulkanPresenter::setDiagnosticTwoPassPipelines(
    const VulkanSceneRenderTargets& scene_targets,
    VkPipeline scene_pipeline, VkPipelineLayout scene_pipeline_layout,
    const std::array<VkDescriptorSet, kFramesInFlight>& scene_descriptor_sets,
    VkPipeline post_pipeline, VkPipelineLayout post_pipeline_layout,
    const std::array<VkDescriptorSet, kFramesInFlight>& post_descriptor_sets,
    std::string& error) {
    error.clear();
    if (!initialized_ || context_ == nullptr || render_pass_ == VK_NULL_HANDLE) {
        error = "Two-pass diagnostic pipelines require an initialized presenter.";
        return false;
    }
    if (!scene_targets.initialized()) {
        error = "Two-pass diagnostic pipelines require initialized HDR Scene Render targets.";
        return false;
    }
    if (scene_pipeline == VK_NULL_HANDLE || scene_pipeline_layout == VK_NULL_HANDLE ||
        post_pipeline == VK_NULL_HANDLE || post_pipeline_layout == VK_NULL_HANDLE) {
        error = "Scene and Post pipelines and pipeline layouts must all be valid.";
        return false;
    }
    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        if (scene_descriptor_sets[slot] == VK_NULL_HANDLE ||
            post_descriptor_sets[slot] == VK_NULL_HANDLE) {
            error = "Every frame slot must provide Scene and Post descriptor sets.";
            return false;
        }
    }

    clearDiagnosticPipeline();
    diagnostic_scene_targets_ = &scene_targets;
    diagnostic_scene_pipeline_ = scene_pipeline;
    diagnostic_scene_pipeline_layout_ = scene_pipeline_layout;
    diagnostic_scene_descriptor_sets_ = scene_descriptor_sets;
    diagnostic_post_pipeline_ = post_pipeline;
    diagnostic_post_pipeline_layout_ = post_pipeline_layout;
    diagnostic_post_descriptor_sets_ = post_descriptor_sets;
    diagnostic_pipeline_format_ = surface_format_;
    return true;
}

void VulkanPresenter::clearDiagnosticPipeline() noexcept {
    diagnostic_pipeline_ = VK_NULL_HANDLE;
    diagnostic_pipeline_layout_ = VK_NULL_HANDLE;
    diagnostic_descriptor_sets_ = {};
    diagnostic_scene_targets_ = nullptr;
    diagnostic_scene_pipeline_ = VK_NULL_HANDLE;
    diagnostic_scene_pipeline_layout_ = VK_NULL_HANDLE;
    diagnostic_scene_descriptor_sets_ = {};
    diagnostic_post_pipeline_ = VK_NULL_HANDLE;
    diagnostic_post_pipeline_layout_ = VK_NULL_HANDLE;
    diagnostic_post_descriptor_sets_ = {};
    diagnostic_pipeline_format_ = VK_FORMAT_UNDEFINED;
}

bool VulkanPresenter::drawFrame(std::uint32_t width, std::uint32_t height, bool& presented,
                                std::string& error) {
    error.clear();
    presented = false;
    if (!initialized_ || context_ == nullptr || context_->device() == VK_NULL_HANDLE) {
        error = "VulkanPresenter is not initialized.";
        return false;
    }

    if (width == 0 || height == 0) {
        paused_ = true;
        swapchain_dirty_ = true;
        return true;
    }
    paused_ = false;

    if (width != extent_.width || height != extent_.height) {
        notifyResize("window extent changed");
    }
    if (swapchain_dirty_ && !recreateSwapchain(width, height, error)) {
        return false;
    }
    if (paused_ || swapchain_ == VK_NULL_HANDLE) {
        return true;
    }

    FrameSlot& frame = frames_[current_frame_];
    VkResult result = vkWaitForFences(context_->device(), 1, &frame.in_flight, VK_TRUE,
                                      std::numeric_limits<std::uint64_t>::max());
    if (result != VK_SUCCESS) {
        error = vkResultText("vkWaitForFences(frameInFlight)", result);
        return false;
    }
    if (frame.timestamp_pending && !collectGpuTimestamps(frame, error)) return false;

    std::uint32_t image_index = 0;
    // Keep acquire bounded so the X11 event loop can observe minimization,
    // output changes and close requests even when the surface stops producing images.
    constexpr std::uint64_t kAcquirePollTimeoutNs = 100'000'000ULL;
    result = vkAcquireNextImageKHR(context_->device(), swapchain_, kAcquirePollTimeoutNs,
                                   frame.image_available, VK_NULL_HANDLE, &image_index);
    if (result == VK_TIMEOUT) {
        return true;
    }
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        notifyResize("vkAcquireNextImageKHR returned OUT_OF_DATE");
        return true;  // The frame fence remains signaled; do not reset it here.
    }
    const bool acquire_suboptimal = result == VK_SUBOPTIMAL_KHR;
    if (result != VK_SUCCESS && !acquire_suboptimal) {
        error = vkResultText("vkAcquireNextImageKHR", result);
        return false;
    }
    if (image_index >= framebuffers_.size() || image_index >= render_finished_.size()) {
        error = "vkAcquireNextImageKHR returned an out-of-range swapchain image index.";
        return false;
    }
    if (!waitForPresentFence(image_index, error)) return false;

    if (images_in_flight_[image_index] != VK_NULL_HANDLE &&
        images_in_flight_[image_index] != frame.in_flight) {
        result = vkWaitForFences(context_->device(), 1, &images_in_flight_[image_index],
                                 VK_TRUE, std::numeric_limits<std::uint64_t>::max());
        if (result != VK_SUCCESS) {
            error = vkResultText("vkWaitForFences(swapchainImage)", result);
            return false;
        }
    }

    images_in_flight_[image_index] = frame.in_flight;

    result = vkResetCommandBuffer(frame.command_buffer, 0);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkResetCommandBuffer", result);
        return false;
    }
    if (!recordClear(frame.command_buffer, image_index, error)) return false;

    // Reset only after a successful acquire and immediately before a submission that
    // will signal this fence. An OUT_OF_DATE acquire must never strand an unsignaled fence.
    result = vkResetFences(context_->device(), 1, &frame.in_flight);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkResetFences(frameInFlight)", result);
        return false;
    }

    const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &frame.image_available;
    submit.pWaitDstStageMask = &wait_stage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &frame.command_buffer;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &render_finished_[image_index];

    result = vkQueueSubmit(context_->graphicsQueue(), 1, &submit, frame.in_flight);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkQueueSubmit", result);
        return false;
    }
    if (frame.timestamp_recorded) {
        frame.timestamp_pending = true;
        frame.timestamp_frame = ++timestamp_frame_counter_;
        frame.timestamp_recorded = false;
    }

    VkSwapchainPresentFenceInfoEXT present_fence_info{};
    if (context_->swapchainMaintenance1Enabled()) {
        if (image_index >= present_fences_.size() || image_index >= present_fence_pending_.size()) {
            error = "The acquired swapchain image has no associated present fence.";
            return false;
        }
        present_fence_info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_PRESENT_FENCE_INFO_EXT;
        present_fence_info.swapchainCount = 1;
        present_fence_info.pFences = &present_fences_[image_index];
    }

    VkPresentInfoKHR present{};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.pNext = context_->swapchainMaintenance1Enabled() ? &present_fence_info : nullptr;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &render_finished_[image_index];
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain_;
    present.pImageIndices = &image_index;
    result = vkQueuePresentKHR(context_->presentQueue(), &present);
    const bool present_suboptimal = result == VK_SUBOPTIMAL_KHR;
    const bool present_out_of_date = result == VK_ERROR_OUT_OF_DATE_KHR;
    const bool present_request_enqueued =
        result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR ||
        result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_ERROR_SURFACE_LOST_KHR ||
        result == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT;
    if (context_->swapchainMaintenance1Enabled() && present_request_enqueued) {
        // The present fence signals after the presentation engine has released its references
        // to the present resources and consumed/reset the binary wait semaphore payload.
        present_fence_pending_[image_index] = 1;
    }

    current_frame_ = (current_frame_ + 1U) % kFramesInFlight;

    if (present_out_of_date) {
        notifyResize("vkQueuePresentKHR returned OUT_OF_DATE");
        return true;
    }
    if (result != VK_SUCCESS && !present_suboptimal) {
        error = vkResultText("vkQueuePresentKHR", result);
        return false;
    }

    presented = true;
    ++presented_frames_;
    if (acquire_suboptimal || present_suboptimal) {
        notifyResize("acquire/present returned SUBOPTIMAL");
    }
    return true;
}

bool VulkanPresenter::recreateSwapchain(std::uint32_t width, std::uint32_t height,
                                        std::string& error) {
    error.clear();

    VkSurfaceCapabilitiesKHR capabilities{};
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> present_modes;
    if (!querySurfaceSupport(context_->physicalDevice(), context_->surface(), capabilities,
                             formats, present_modes, error)) {
        return false;
    }
    if (std::find(present_modes.begin(), present_modes.end(), VK_PRESENT_MODE_FIFO_KHR) ==
        present_modes.end()) {
        error = "The Vulkan surface does not report the required FIFO present mode.";
        return false;
    }
    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0) {
        error = "The Vulkan surface does not support VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT.";
        return false;
    }

    VkSurfaceFormatKHR selected_format{};
    if (!chooseSurfaceFormat(formats, selected_format, error)) return false;

    VkExtent2D new_extent{};
    if (capabilities.currentExtent.width != std::numeric_limits<std::uint32_t>::max()) {
        new_extent = capabilities.currentExtent;
    } else {
        new_extent.width = std::clamp(width, capabilities.minImageExtent.width,
                                      capabilities.maxImageExtent.width);
        new_extent.height = std::clamp(height, capabilities.minImageExtent.height,
                                       capabilities.maxImageExtent.height);
    }
    if (new_extent.width == 0 || new_extent.height == 0) {
        paused_ = true;
        swapchain_dirty_ = true;
        return true;
    }

    std::uint32_t image_count = capabilities.minImageCount + 1U;
    if (capabilities.maxImageCount > 0 && image_count > capabilities.maxImageCount) {
        image_count = capabilities.maxImageCount;
    }
    if (image_count < capabilities.minImageCount) {
        error = "The Vulkan surface returned an invalid swapchain image-count range.";
        return false;
    }

    const VkCompositeAlphaFlagBitsKHR composite_alpha =
        chooseCompositeAlpha(capabilities.supportedCompositeAlpha);
    if (composite_alpha == 0) {
        error = "The Vulkan surface reports no supported composite-alpha mode.";
        return false;
    }

    const std::array<std::uint32_t, 2> queue_families{
        context_->graphicsQueueFamilyIndex(), context_->presentQueueFamilyIndex()
    };

    VkSwapchainCreateInfoKHR create_info{};
    create_info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    create_info.surface = context_->surface();
    create_info.minImageCount = image_count;
    create_info.imageFormat = selected_format.format;
    create_info.imageColorSpace = selected_format.colorSpace;
    create_info.imageExtent = new_extent;
    create_info.imageArrayLayers = 1;
    create_info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (queue_families[0] != queue_families[1]) {
        create_info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        create_info.queueFamilyIndexCount = static_cast<std::uint32_t>(queue_families.size());
        create_info.pQueueFamilyIndices = queue_families.data();
    } else {
        create_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }
    create_info.preTransform = capabilities.currentTransform;
    create_info.compositeAlpha = composite_alpha;
    create_info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    create_info.clipped = VK_TRUE;
    create_info.oldSwapchain = swapchain_;

    const bool replacing_swapchain = swapchain_ != VK_NULL_HANDLE;
    std::cout << "[Vulkan][INFO] " << (replacing_swapchain ? "Recreating" : "Creating")
              << " swapchain (" << resize_reason_ << ") for "
              << new_extent.width << 'x' << new_extent.height << ".\n";

    // This is a rare resize path, not part of the steady-state frame loop. Device idle
    // retires graphics submissions; present fences separately retire presentation-engine
    // references to wait semaphores and the old swapchain.
    VkResult result = vkDeviceWaitIdle(context_->device());
    if (result != VK_SUCCESS) {
        error = vkResultText("vkDeviceWaitIdle(before swapchain recreation)", result);
        return false;
    }
    if (!waitForAllPresentFences(error)) return false;

    VkSwapchainKHR replacement = VK_NULL_HANDLE;
    result = vkCreateSwapchainKHR(context_->device(), &create_info, nullptr, &replacement);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkCreateSwapchainKHR", result);
        return false;
    }

    const VkSwapchainKHR previous = swapchain_;
    destroySwapchainDependents();
    if (previous != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(context_->device(), previous, nullptr);
    }
    swapchain_ = replacement;
    surface_format_ = selected_format.format;
    extent_ = new_extent;

    if (!createSwapchainDependents(error)) {
        destroySwapchainDependents();
        vkDestroySwapchainKHR(context_->device(), swapchain_, nullptr);
        swapchain_ = VK_NULL_HANDLE;
        extent_ = {};
        return false;
    }

    swapchain_dirty_ = false;
    paused_ = false;
    resize_reason_ = "none";
    if (replacing_swapchain) {
        ++swapchain_recreations_;
    }

    std::cout << "[Vulkan][INFO] Swapchain ready: " << extent_.width << 'x' << extent_.height
              << ", " << swapchain_images_.size() << " images, "
              << formatName(surface_format_) << ", FIFO.\n";
    return true;
}

bool VulkanPresenter::createSwapchainDependents(std::string& error) {
    std::uint32_t image_count = 0;
    VkResult result = vkGetSwapchainImagesKHR(context_->device(), swapchain_, &image_count, nullptr);
    if (result != VK_SUCCESS || image_count == 0) {
        error = result == VK_SUCCESS ? "vkGetSwapchainImagesKHR returned zero images."
                                     : vkResultText("vkGetSwapchainImagesKHR(count)", result);
        return false;
    }
    swapchain_images_.resize(image_count);
    result = vkGetSwapchainImagesKHR(context_->device(), swapchain_, &image_count,
                                     swapchain_images_.data());
    if (result != VK_SUCCESS && result != VK_INCOMPLETE) {
        error = vkResultText("vkGetSwapchainImagesKHR(values)", result);
        return false;
    }
    swapchain_images_.resize(image_count);

    if (!createImageViews(error) || !createRenderPass(error) ||
        !createFramebuffers(error) || !createPresentSemaphores(error) ||
        !createPresentFences(error)) {
        return false;
    }
    images_in_flight_.assign(swapchain_images_.size(), VK_NULL_HANDLE);
    return true;
}

bool VulkanPresenter::createImageViews(std::string& error) {
    image_views_.reserve(swapchain_images_.size());
    for (VkImage image : swapchain_images_) {
        VkImageViewCreateInfo create_info{};
        create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        create_info.image = image;
        create_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
        create_info.format = surface_format_;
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
        const VkResult result =
            vkCreateImageView(context_->device(), &create_info, nullptr, &view);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateImageView", result);
            return false;
        }
        image_views_.push_back(view);
    }
    return true;
}

bool VulkanPresenter::createRenderPass(std::string& error) {
    VkAttachmentDescription color_attachment{};
    color_attachment.format = surface_format_;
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
    // The acquire semaphore is waited at COLOR_ATTACHMENT_OUTPUT in vkQueueSubmit.
    // Keep this external dependency in the same stage scope so the automatic
    // initial-layout transition cannot run before the presentation engine releases
    // the acquired swapchain image.
    dependencies[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    dependencies[1].srcSubpass = 0;
    dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[1].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo create_info{};
    create_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    create_info.attachmentCount = 1;
    create_info.pAttachments = &color_attachment;
    create_info.subpassCount = 1;
    create_info.pSubpasses = &subpass;
    create_info.dependencyCount = static_cast<std::uint32_t>(dependencies.size());
    create_info.pDependencies = dependencies.data();

    const VkResult result =
        vkCreateRenderPass(context_->device(), &create_info, nullptr, &render_pass_);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkCreateRenderPass", result);
        return false;
    }
    return true;
}

bool VulkanPresenter::createFramebuffers(std::string& error) {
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
            vkCreateFramebuffer(context_->device(), &create_info, nullptr, &framebuffer);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateFramebuffer", result);
            return false;
        }
        framebuffers_.push_back(framebuffer);
    }
    return true;
}

bool VulkanPresenter::createPresentSemaphores(std::string& error) {
    render_finished_.reserve(swapchain_images_.size());
    VkSemaphoreCreateInfo semaphore_info{};
    semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    for (std::size_t i = 0; i < swapchain_images_.size(); ++i) {
        VkSemaphore semaphore = VK_NULL_HANDLE;
        const VkResult result =
            vkCreateSemaphore(context_->device(), &semaphore_info, nullptr, &semaphore);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateSemaphore(renderFinished)", result);
            return false;
        }
        render_finished_.push_back(semaphore);
    }
    return true;
}

bool VulkanPresenter::createPresentFences(std::string& error) {
    if (!context_->swapchainMaintenance1Enabled()) return true;

    VkFenceCreateInfo fence_info{};
    fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    present_fences_.reserve(swapchain_images_.size());
    present_fence_pending_.reserve(swapchain_images_.size());
    for (std::size_t i = 0; i < swapchain_images_.size(); ++i) {
        VkFence fence = VK_NULL_HANDLE;
        const VkResult result = vkCreateFence(context_->device(), &fence_info, nullptr, &fence);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateFence(presentFence)", result);
            return false;
        }
        present_fences_.push_back(fence);
        present_fence_pending_.push_back(0);
    }
    return true;
}

bool VulkanPresenter::waitForPresentFence(std::uint32_t image_index, std::string& error) {
    if (!context_->swapchainMaintenance1Enabled()) return true;
    if (image_index >= present_fences_.size() || image_index >= present_fence_pending_.size()) {
        error = "Cannot wait for a present fence outside the swapchain image range.";
        return false;
    }
    if (present_fence_pending_[image_index] == 0) return true;

    const VkFence fence = present_fences_[image_index];
    VkResult result = vkWaitForFences(context_->device(), 1, &fence, VK_TRUE,
                                      std::numeric_limits<std::uint64_t>::max());
    if (result != VK_SUCCESS) {
        error = vkResultText("vkWaitForFences(presentFence)", result);
        return false;
    }
    result = vkResetFences(context_->device(), 1, &fence);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkResetFences(presentFence)", result);
        return false;
    }
    present_fence_pending_[image_index] = 0;
    return true;
}

bool VulkanPresenter::waitForAllPresentFences(std::string& error) {
    if (!context_->swapchainMaintenance1Enabled()) return true;
    for (std::size_t i = 0; i < present_fences_.size(); ++i) {
        if (i >= present_fence_pending_.size() || present_fence_pending_[i] == 0) continue;
        const VkFence fence = present_fences_[i];
        const VkResult result = vkWaitForFences(context_->device(), 1, &fence, VK_TRUE,
                                                std::numeric_limits<std::uint64_t>::max());
        if (result != VK_SUCCESS) {
            error = vkResultText("vkWaitForFences(presentFence during swapchain retirement)", result);
            return false;
        }
        present_fence_pending_[i] = 0;
    }
    return true;
}

bool VulkanPresenter::recordClear(VkCommandBuffer command_buffer, std::uint32_t image_index,
                                  std::string& error) {
    const bool diagnostic_two_pass = diagnostic_scene_targets_ != nullptr;
    if ((diagnostic_pipeline_ != VK_NULL_HANDLE || diagnostic_two_pass) &&
        diagnostic_pipeline_format_ != surface_format_) {
        error = "A diagnostic pipeline is incompatible with the recreated swapchain format.";
        return false;
    }
    if (diagnostic_two_pass &&
        (!diagnostic_scene_targets_->initialized() ||
         diagnostic_scene_targets_->framebuffer(current_frame_) == VK_NULL_HANDLE)) {
        error = "The current frame slot has no initialized HDR Scene Render framebuffer.";
        return false;
    }

    VkCommandBufferBeginInfo begin_info{};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VkResult result = vkBeginCommandBuffer(command_buffer, &begin_info);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkBeginCommandBuffer", result);
        return false;
    }

    FrameSlot& timestamp_frame = frames_[current_frame_];
    timestamp_frame.timestamp_recorded = false;
    const bool record_timestamps = gpu_timestamps_enabled_ && diagnostic_two_pass &&
                                   timestamp_frame.timestamp_pool != VK_NULL_HANDLE;
    if (record_timestamps) {
        vkCmdResetQueryPool(command_buffer, timestamp_frame.timestamp_pool, 0, 4);
        vkCmdWriteTimestamp(command_buffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                            timestamp_frame.timestamp_pool, 0);
    }

    if (diagnostic_two_pass) {
        const VkExtent2D scene_extent = diagnostic_scene_targets_->extent();
        VkClearValue scene_clear{};
        scene_clear.color.float32[0] = 0.035F;
        scene_clear.color.float32[1] = 0.012F;
        scene_clear.color.float32[2] = 0.085F;
        scene_clear.color.float32[3] = 1.0F;

        VkRenderPassBeginInfo scene_begin{};
        scene_begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        scene_begin.renderPass = diagnostic_scene_targets_->renderPass();
        scene_begin.framebuffer = diagnostic_scene_targets_->framebuffer(current_frame_);
        scene_begin.renderArea.offset = {0, 0};
        scene_begin.renderArea.extent = scene_extent;
        scene_begin.clearValueCount = 1;
        scene_begin.pClearValues = &scene_clear;

        vkCmdBeginRenderPass(command_buffer, &scene_begin, VK_SUBPASS_CONTENTS_INLINE);
        const VkViewport scene_viewport{
            0.0F, 0.0F, static_cast<float>(scene_extent.width),
            static_cast<float>(scene_extent.height), 0.0F, 1.0F
        };
        const VkRect2D scene_scissor{{0, 0}, scene_extent};
        const VkDescriptorSet scene_set =
            diagnostic_scene_descriptor_sets_[current_frame_];

        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          diagnostic_scene_pipeline_);
        vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                diagnostic_scene_pipeline_layout_, 0, 1, &scene_set,
                                0, nullptr);
        vkCmdSetViewport(command_buffer, 0, 1, &scene_viewport);
        vkCmdSetScissor(command_buffer, 0, 1, &scene_scissor);
        vkCmdDraw(command_buffer, 3, 1, 0, 0);
        vkCmdEndRenderPass(command_buffer);
        if (record_timestamps) {
            vkCmdWriteTimestamp(command_buffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                                timestamp_frame.timestamp_pool, 1);
        }
    }

    VkClearValue clear{};
    clear.color.float32[0] = 0.20f;
    clear.color.float32[1] = 0.015f;
    clear.color.float32[2] = 0.32f;
    clear.color.float32[3] = 1.0f;

    if (record_timestamps) {
        vkCmdWriteTimestamp(command_buffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                            timestamp_frame.timestamp_pool, 2);
    }
    VkRenderPassBeginInfo render_begin{};
    render_begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    render_begin.renderPass = render_pass_;
    render_begin.framebuffer = framebuffers_[image_index];
    render_begin.renderArea.offset = {0, 0};
    render_begin.renderArea.extent = extent_;
    render_begin.clearValueCount = 1;
    render_begin.pClearValues = &clear;

    vkCmdBeginRenderPass(command_buffer, &render_begin, VK_SUBPASS_CONTENTS_INLINE);
    if (diagnostic_two_pass) {
        const VkViewport post_viewport{
            0.0F, 0.0F, static_cast<float>(extent_.width),
            static_cast<float>(extent_.height), 0.0F, 1.0F
        };
        const VkRect2D post_scissor{{0, 0}, extent_};
        const VkDescriptorSet post_set =
            diagnostic_post_descriptor_sets_[current_frame_];

        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          diagnostic_post_pipeline_);
        vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                diagnostic_post_pipeline_layout_, 0, 1, &post_set,
                                0, nullptr);
        vkCmdSetViewport(command_buffer, 0, 1, &post_viewport);
        vkCmdSetScissor(command_buffer, 0, 1, &post_scissor);
        vkCmdDraw(command_buffer, 3, 1, 0, 0);
    } else if (diagnostic_pipeline_ != VK_NULL_HANDLE) {
        const VkViewport viewport{
            0.0F, 0.0F, static_cast<float>(extent_.width),
            static_cast<float>(extent_.height), 0.0F, 1.0F
        };
        const VkRect2D scissor{{0, 0}, extent_};
        const VkDescriptorSet descriptor_set = diagnostic_descriptor_sets_[current_frame_];

        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          diagnostic_pipeline_);
        vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                diagnostic_pipeline_layout_, 0, 1, &descriptor_set,
                                0, nullptr);
        vkCmdSetViewport(command_buffer, 0, 1, &viewport);
        vkCmdSetScissor(command_buffer, 0, 1, &scissor);
        vkCmdDraw(command_buffer, 3, 1, 0, 0);
    }
    vkCmdEndRenderPass(command_buffer);
    if (record_timestamps) {
        vkCmdWriteTimestamp(command_buffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                            timestamp_frame.timestamp_pool, 3);
        timestamp_frame.timestamp_recorded = true;
    }

    result = vkEndCommandBuffer(command_buffer);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkEndCommandBuffer", result);
        return false;
    }
    return true;
}

void VulkanPresenter::destroySwapchainDependents() noexcept {
    if (context_ == nullptr || context_->device() == VK_NULL_HANDLE) return;

    for (VkFramebuffer framebuffer : framebuffers_) {
        if (framebuffer != VK_NULL_HANDLE) {
            vkDestroyFramebuffer(context_->device(), framebuffer, nullptr);
        }
    }
    framebuffers_.clear();

    if (render_pass_ != VK_NULL_HANDLE) {
        vkDestroyRenderPass(context_->device(), render_pass_, nullptr);
        render_pass_ = VK_NULL_HANDLE;
    }

    for (VkImageView view : image_views_) {
        if (view != VK_NULL_HANDLE) {
            vkDestroyImageView(context_->device(), view, nullptr);
        }
    }
    image_views_.clear();

    for (VkSemaphore semaphore : render_finished_) {
        if (semaphore != VK_NULL_HANDLE) {
            vkDestroySemaphore(context_->device(), semaphore, nullptr);
        }
    }
    render_finished_.clear();

    for (VkFence fence : present_fences_) {
        if (fence != VK_NULL_HANDLE) vkDestroyFence(context_->device(), fence, nullptr);
    }
    present_fences_.clear();
    present_fence_pending_.clear();

    swapchain_images_.clear();
    images_in_flight_.clear();
    surface_format_ = VK_FORMAT_UNDEFINED;
    extent_ = {};
}

void VulkanPresenter::destroyFrameResources() noexcept {
    if (context_ == nullptr || context_->device() == VK_NULL_HANDLE) return;

    for (auto& frame : frames_) {
        if (frame.image_available != VK_NULL_HANDLE) {
            vkDestroySemaphore(context_->device(), frame.image_available, nullptr);
            frame.image_available = VK_NULL_HANDLE;
        }
        if (frame.timestamp_pool != VK_NULL_HANDLE) {
            vkDestroyQueryPool(context_->device(), frame.timestamp_pool, nullptr);
            frame.timestamp_pool = VK_NULL_HANDLE;
        }
        if (frame.in_flight != VK_NULL_HANDLE) {
            vkDestroyFence(context_->device(), frame.in_flight, nullptr);
            frame.in_flight = VK_NULL_HANDLE;
        }
        frame.timestamp_pending = false;
        frame.timestamp_recorded = false;
        frame.command_buffer = VK_NULL_HANDLE;
    }
    if (command_pool_ != VK_NULL_HANDLE) {
        vkDestroyCommandPool(context_->device(), command_pool_, nullptr);
        command_pool_ = VK_NULL_HANDLE;
    }
}

void VulkanPresenter::shutdown() noexcept {
    if (context_ != nullptr && context_->device() != VK_NULL_HANDLE) {
        // Shutdown waits for both graphics submissions and explicit WSI present fences.
        const VkResult idle_result = vkDeviceWaitIdle(context_->device());
        if (idle_result == VK_SUCCESS) {
            std::string present_wait_error;
            if (!waitForAllPresentFences(present_wait_error)) {
                std::cerr << "[Vulkan][ERROR] " << present_wait_error << '\n';
            }
        } else {
            std::cerr << "[Vulkan][ERROR] "
                      << vkResultText("vkDeviceWaitIdle during presenter shutdown", idle_result) << '\n';
        }
        destroySwapchainDependents();
        if (swapchain_ != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(context_->device(), swapchain_, nullptr);
            swapchain_ = VK_NULL_HANDLE;
        }
        destroyFrameResources();
    }

    clearDiagnosticPipeline();
    context_ = nullptr;
    current_frame_ = 0;
    presented_frames_ = 0;
    swapchain_recreations_ = 0;
    timestamp_frame_counter_ = 0;
    gpu_timestamp_samples_.clear();
    gpu_timestamps_enabled_ = false;
    initialized_ = false;
    swapchain_dirty_ = true;
    paused_ = false;
    resize_reason_ = "initial creation";
}

}  // namespace gargantua::graphics
