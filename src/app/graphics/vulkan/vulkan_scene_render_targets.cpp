#include "app/graphics/vulkan/vulkan_scene_render_targets.h"

#include <array>
#include <cstdint>
#include <string>

namespace gargantua::graphics {
namespace {

constexpr VkImageUsageFlags kSceneImageUsage =
    VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;

bool fail(std::string& error, const std::string& message) {
    error = message;
    return false;
}

std::string vkResultText(const char* operation, VkResult result) {
    return std::string(operation) + " failed with VkResult " +
           std::to_string(static_cast<int>(result));
}

bool findDeviceLocalMemoryType(const VulkanContext& context,
                               std::uint32_t type_bits,
                               std::uint32_t& memory_type_index) {
    VkPhysicalDeviceMemoryProperties properties{};
    vkGetPhysicalDeviceMemoryProperties(context.physicalDevice(), &properties);

    for (std::uint32_t index = 0; index < properties.memoryTypeCount; ++index) {
        if ((type_bits & (1U << index)) == 0U) continue;
        const VkMemoryPropertyFlags flags =
            properties.memoryTypes[index].propertyFlags;
        if ((flags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0U) {
            memory_type_index = index;
            return true;
        }
    }
    return false;
}

}  // namespace

VulkanSceneRenderTargets::~VulkanSceneRenderTargets() {
    shutdown();
}

VkExtent2D VulkanSceneRenderTargets::sceneExtentForOutput(
    VkExtent2D output_extent, std::uint32_t render_scale_percent) noexcept {
    if (render_scale_percent == 0U || render_scale_percent > 100U) return {};
    const auto scaled = [render_scale_percent](std::uint32_t value) {
        const std::uint64_t numerator =
            static_cast<std::uint64_t>(value) * render_scale_percent + 50U;
        std::uint64_t rounded = numerator / 100U;
        if (rounded == 0U) rounded = 1U;
        if (value >= 2U && rounded < 2U) rounded = 2U;
        // Keep the scaled render target even-sized for stable raster/sample geometry.
        if (rounded > 1U && (rounded & 1U) != 0U) ++rounded;
        return static_cast<std::uint32_t>(rounded);
    };
    return VkExtent2D{scaled(output_extent.width), scaled(output_extent.height)};
}

bool VulkanSceneRenderTargets::initialize(VulkanContext& context,
                                          VkExtent2D output_extent,
                                          std::string& error,
                                          std::uint32_t render_scale_percent) {
    error.clear();
    if (context_ != nullptr) {
        return fail(error, "VulkanSceneRenderTargets is already initialized.");
    }
    if (!context.initialized()) {
        return fail(error, "Scene Render targets require an initialized VulkanContext.");
    }
    if (output_extent.width == 0U || output_extent.height == 0U) {
        return fail(error, "Scene Render targets cannot use a zero-sized output extent.");
    }
    if (render_scale_percent == 0U || render_scale_percent > 100U) {
        return fail(error, "Scene Render scale must be between 1 and 100 percent.");
    }

    context_ = &context;
    output_extent_ = output_extent;
    render_scale_percent_ = render_scale_percent;
    scene_extent_ = sceneExtentForOutput(output_extent, render_scale_percent_);

    if (!validateFormatSupport(scene_extent_, error) ||
        !createRenderPass(error) ||
        !createFrameTargets(error)) {
        shutdown();
        return false;
    }

    error.clear();
    return true;
}

bool VulkanSceneRenderTargets::resize(VkExtent2D output_extent,
                                      std::string& error) {
    error.clear();
    if (context_ == nullptr || context_->device() == VK_NULL_HANDLE ||
        render_pass_ == VK_NULL_HANDLE) {
        return fail(error, "VulkanSceneRenderTargets is not initialized.");
    }
    if (output_extent.width == 0U || output_extent.height == 0U) {
        return fail(error, "Scene Render target resize requires a non-zero output extent.");
    }
    if (initialized() &&
        output_extent.width == output_extent_.width &&
        output_extent.height == output_extent_.height) {
        return true;
    }

    const VkExtent2D new_scene_extent =
        sceneExtentForOutput(output_extent, render_scale_percent_);
    if (initialized() &&
        new_scene_extent.width == scene_extent_.width &&
        new_scene_extent.height == scene_extent_.height) {
        output_extent_ = output_extent;
        return true;
    }

    const VkResult idle_result = vkDeviceWaitIdle(context_->device());
    if (idle_result != VK_SUCCESS) {
        return fail(error, vkResultText("vkDeviceWaitIdle(Scene Render target resize)",
                                        idle_result));
    }

    destroyFrameTargets();
    scene_extent_ = new_scene_extent;
    if (!validateFormatSupport(scene_extent_, error) ||
        !createFrameTargets(error)) {
        destroyFrameTargets();
        scene_extent_ = {};
        return false;
    }

    output_extent_ = output_extent;
    error.clear();
    return true;
}

bool VulkanSceneRenderTargets::validateFormatSupport(
    VkExtent2D extent, std::string& error) const {
    if (context_ == nullptr || extent.width == 0U || extent.height == 0U) {
        return fail(error, "Cannot validate the HDR Scene Render format for an empty extent.");
    }

    VkFormatProperties format_properties{};
    vkGetPhysicalDeviceFormatProperties(context_->physicalDevice(), kFormat,
                                        &format_properties);
    constexpr VkFormatFeatureFlags kRequiredFeatures =
        VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    if ((format_properties.optimalTilingFeatures & kRequiredFeatures) !=
        kRequiredFeatures) {
        return fail(error,
                    "RGBA16F optimal images must support color attachment, sampled "
                    "image and linear filtering features.");
    }

    VkImageFormatProperties image_properties{};
    const VkResult result = vkGetPhysicalDeviceImageFormatProperties(
        context_->physicalDevice(), kFormat, VK_IMAGE_TYPE_2D,
        VK_IMAGE_TILING_OPTIMAL, kSceneImageUsage, 0, &image_properties);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkGetPhysicalDeviceImageFormatProperties(RGBA16F)",
                                        result));
    }
    if (extent.width > image_properties.maxExtent.width ||
        extent.height > image_properties.maxExtent.height ||
        image_properties.maxExtent.depth < 1U ||
        (image_properties.sampleCounts & VK_SAMPLE_COUNT_1_BIT) == 0U) {
        return fail(error, "The requested RGBA16F Scene Render extent exceeds device limits.");
    }

    constexpr std::uint64_t kBytesPerPixel = 8U;
    const std::uint64_t byte_count =
        static_cast<std::uint64_t>(extent.width) * extent.height * kBytesPerPixel;
    if (byte_count > image_properties.maxResourceSize) {
        return fail(error, "The RGBA16F Scene Render image exceeds maxResourceSize.");
    }
    return true;
}

bool VulkanSceneRenderTargets::createRenderPass(std::string& error) {
    VkAttachmentDescription color_attachment{};
    color_attachment.format = kFormat;
    color_attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    color_attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color_attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color_attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color_attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color_attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    color_attachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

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
    dependencies[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
    dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    // These are whole-image dependencies: the later Post pass samples the full
    // scene image, so framebuffer-local BY_REGION scope is not sufficient.
    dependencies[0].dependencyFlags = 0;

    dependencies[1].srcSubpass = 0;
    dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    dependencies[1].dependencyFlags = 0;

    VkRenderPassCreateInfo create_info{};
    create_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    create_info.attachmentCount = 1;
    create_info.pAttachments = &color_attachment;
    create_info.subpassCount = 1;
    create_info.pSubpasses = &subpass;
    create_info.dependencyCount = static_cast<std::uint32_t>(dependencies.size());
    create_info.pDependencies = dependencies.data();

    const VkResult result = vkCreateRenderPass(
        context_->device(), &create_info, nullptr, &render_pass_);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateRenderPass(Scene Render HDR)", result));
    }
    return true;
}

bool VulkanSceneRenderTargets::createFrameTarget(FrameTarget& target,
                                                 std::string& error) {
    VkImageCreateInfo image_info{};
    image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image_info.imageType = VK_IMAGE_TYPE_2D;
    image_info.format = kFormat;
    image_info.extent = VkExtent3D{scene_extent_.width, scene_extent_.height, 1U};
    image_info.mipLevels = 1;
    image_info.arrayLayers = 1;
    image_info.samples = VK_SAMPLE_COUNT_1_BIT;
    image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
    image_info.usage = kSceneImageUsage;
    image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VkResult result = vkCreateImage(context_->device(), &image_info, nullptr,
                                    &target.image);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateImage(Scene Render HDR)", result));
    }

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(context_->device(), target.image, &requirements);

    std::uint32_t memory_type_index = UINT32_MAX;
    if (!findDeviceLocalMemoryType(*context_, requirements.memoryTypeBits,
                                   memory_type_index)) {
        return fail(error, "No device-local Vulkan memory type for Scene Render HDR image.");
    }

    VkMemoryAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memory_type_index;
    result = vkAllocateMemory(context_->device(), &allocation, nullptr,
                              &target.memory);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkAllocateMemory(Scene Render HDR)", result));
    }

    result = vkBindImageMemory(context_->device(), target.image, target.memory, 0);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkBindImageMemory(Scene Render HDR)", result));
    }

    VkImageViewCreateInfo view_info{};
    view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_info.image = target.image;
    view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view_info.format = kFormat;
    view_info.components = VkComponentMapping{
        VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY
    };
    view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    view_info.subresourceRange.baseMipLevel = 0;
    view_info.subresourceRange.levelCount = 1;
    view_info.subresourceRange.baseArrayLayer = 0;
    view_info.subresourceRange.layerCount = 1;

    result = vkCreateImageView(context_->device(), &view_info, nullptr,
                               &target.view);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateImageView(Scene Render HDR)", result));
    }

    VkFramebufferCreateInfo framebuffer_info{};
    framebuffer_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    framebuffer_info.renderPass = render_pass_;
    framebuffer_info.attachmentCount = 1;
    framebuffer_info.pAttachments = &target.view;
    framebuffer_info.width = scene_extent_.width;
    framebuffer_info.height = scene_extent_.height;
    framebuffer_info.layers = 1;

    result = vkCreateFramebuffer(context_->device(), &framebuffer_info, nullptr,
                                 &target.framebuffer);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateFramebuffer(Scene Render HDR)", result));
    }
    return true;
}

bool VulkanSceneRenderTargets::createFrameTargets(std::string& error) {
    for (auto& target : frame_targets_) {
        if (!createFrameTarget(target, error)) return false;
    }
    return true;
}

void VulkanSceneRenderTargets::destroyFrameTargets() noexcept {
    if (context_ == nullptr || context_->device() == VK_NULL_HANDLE) {
        frame_targets_ = {};
        return;
    }

    for (auto& target : frame_targets_) {
        if (target.framebuffer != VK_NULL_HANDLE) {
            vkDestroyFramebuffer(context_->device(), target.framebuffer, nullptr);
        }
        target.framebuffer = VK_NULL_HANDLE;
    }
    for (auto& target : frame_targets_) {
        if (target.view != VK_NULL_HANDLE) {
            vkDestroyImageView(context_->device(), target.view, nullptr);
        }
        if (target.image != VK_NULL_HANDLE) {
            vkDestroyImage(context_->device(), target.image, nullptr);
        }
        if (target.memory != VK_NULL_HANDLE) {
            vkFreeMemory(context_->device(), target.memory, nullptr);
        }
        target = {};
    }
}

VkImage VulkanSceneRenderTargets::image(std::uint32_t frame_slot) const noexcept {
    return frame_slot < kFramesInFlight ? frame_targets_[frame_slot].image
                                        : VK_NULL_HANDLE;
}

VkImageView VulkanSceneRenderTargets::imageView(std::uint32_t frame_slot) const noexcept {
    return frame_slot < kFramesInFlight ? frame_targets_[frame_slot].view
                                        : VK_NULL_HANDLE;
}

VkFramebuffer VulkanSceneRenderTargets::framebuffer(std::uint32_t frame_slot) const noexcept {
    return frame_slot < kFramesInFlight ? frame_targets_[frame_slot].framebuffer
                                        : VK_NULL_HANDLE;
}

void VulkanSceneRenderTargets::shutdown() noexcept {
    if (context_ != nullptr && context_->device() != VK_NULL_HANDLE) {
        destroyFrameTargets();
        if (render_pass_ != VK_NULL_HANDLE) {
            vkDestroyRenderPass(context_->device(), render_pass_, nullptr);
        }
    }

    context_ = nullptr;
    output_extent_ = {};
    scene_extent_ = {};
    render_scale_percent_ = kDefaultRenderScalePercent;
    render_pass_ = VK_NULL_HANDLE;
    frame_targets_ = {};
}

}  // namespace gargantua::graphics
