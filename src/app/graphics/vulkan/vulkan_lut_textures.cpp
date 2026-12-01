#include "app/graphics/vulkan/vulkan_lut_textures.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <utility>

namespace gargantua::graphics {
namespace {

struct StagingBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
};

bool fail(std::string& error, const std::string& message) {
    error = message;
    return false;
}

std::string vkResultText(const char* operation, VkResult result) {
    return std::string(operation) + " failed with VkResult " +
           std::to_string(static_cast<int>(result));
}

void destroyStagingBuffer(VkDevice device, StagingBuffer& staging) noexcept {
    if (device != VK_NULL_HANDLE) {
        if (staging.buffer != VK_NULL_HANDLE) {
            vkDestroyBuffer(device, staging.buffer, nullptr);
        }
        if (staging.memory != VK_NULL_HANDLE) {
            vkFreeMemory(device, staging.memory, nullptr);
        }
    }
    staging = {};
}

bool findMemoryType(const VulkanContext& context,
                    std::uint32_t type_bits,
                    VkMemoryPropertyFlags required,
                    VkMemoryPropertyFlags preferred,
                    std::uint32_t& memory_type_index,
                    VkMemoryPropertyFlags& selected_flags) {
    VkPhysicalDeviceMemoryProperties properties{};
    vkGetPhysicalDeviceMemoryProperties(context.physicalDevice(), &properties);

    std::uint32_t fallback_index = UINT32_MAX;
    VkMemoryPropertyFlags fallback_flags = 0;
    for (std::uint32_t index = 0; index < properties.memoryTypeCount; ++index) {
        if ((type_bits & (1U << index)) == 0U) {
            continue;
        }
        const VkMemoryPropertyFlags flags = properties.memoryTypes[index].propertyFlags;
        if ((flags & required) != required) {
            continue;
        }
        if ((flags & preferred) == preferred) {
            memory_type_index = index;
            selected_flags = flags;
            return true;
        }
        if (fallback_index == UINT32_MAX) {
            fallback_index = index;
            fallback_flags = flags;
        }
    }

    if (fallback_index == UINT32_MAX) {
        return false;
    }
    memory_type_index = fallback_index;
    selected_flags = fallback_flags;
    return true;
}

bool createStagingBuffer(VulkanContext& context,
                         const void* source,
                         VkDeviceSize byte_size,
                         StagingBuffer& staging,
                         std::string& error) {
    if (source == nullptr || byte_size == 0) {
        return fail(error, "LUT staging buffer requires non-empty source data");
    }

    VkBufferCreateInfo buffer_info{};
    buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffer_info.size = byte_size;
    buffer_info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkResult result = vkCreateBuffer(context.device(), &buffer_info, nullptr,
                                     &staging.buffer);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateBuffer(LUT staging)", result));
    }

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(context.device(), staging.buffer, &requirements);

    std::uint32_t memory_type_index = UINT32_MAX;
    VkMemoryPropertyFlags memory_flags = 0;
    if (!findMemoryType(context, requirements.memoryTypeBits,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        memory_type_index, memory_flags)) {
        return fail(error, "No host-visible Vulkan memory type for LUT staging");
    }

    VkMemoryAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memory_type_index;
    result = vkAllocateMemory(context.device(), &allocation, nullptr,
                              &staging.memory);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkAllocateMemory(LUT staging)", result));
    }

    result = vkBindBufferMemory(context.device(), staging.buffer, staging.memory, 0);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkBindBufferMemory(LUT staging)", result));
    }

    void* mapped = nullptr;
    result = vkMapMemory(context.device(), staging.memory, 0, VK_WHOLE_SIZE, 0,
                         &mapped);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkMapMemory(LUT staging)", result));
    }

    std::memcpy(mapped, source, static_cast<std::size_t>(byte_size));
    if ((memory_flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0U) {
        VkMappedMemoryRange range{};
        range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
        range.memory = staging.memory;
        range.offset = 0;
        range.size = VK_WHOLE_SIZE;
        result = vkFlushMappedMemoryRanges(context.device(), 1, &range);
    }
    vkUnmapMemory(context.device(), staging.memory);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkFlushMappedMemoryRanges(LUT staging)", result));
    }
    return true;
}

void setColorSubresource(VkImageSubresourceRange& range) {
    range.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    range.baseMipLevel = 0;
    range.levelCount = 1;
    range.baseArrayLayer = 0;
    range.layerCount = 1;
}

}  // namespace

VulkanLutTextures::~VulkanLutTextures() {
    shutdown();
}

bool VulkanLutTextures::createImageResource(VkFormat format,
                                             std::uint32_t width,
                                             VkDeviceSize byte_size,
                                             ImageResource& image,
                                             std::string& error) {
    if (context_ == nullptr || width == 0) {
        return fail(error, "Cannot create LUT image without a valid context/extent");
    }

    const VkPhysicalDevice physical_device = context_->physicalDevice();
    const std::uint32_t max_dimension =
        context_->physicalDeviceProperties().limits.maxImageDimension1D;
    if (width > max_dimension) {
        return fail(error, "LUT width exceeds maxImageDimension1D");
    }

    VkFormatProperties format_properties{};
    vkGetPhysicalDeviceFormatProperties(physical_device, format,
                                        &format_properties);
    const VkFormatFeatureFlags required_features =
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    if ((format_properties.optimalTilingFeatures & required_features) !=
        required_features) {
        return fail(error, "Required sampled/transfer-destination features are "
                           "unavailable for LUT image format " +
                               std::to_string(static_cast<int>(format)));
    }

    VkImageFormatProperties image_properties{};
    const VkResult support_result = vkGetPhysicalDeviceImageFormatProperties(
        physical_device, format, VK_IMAGE_TYPE_1D, VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, 0,
        &image_properties);
    if (support_result != VK_SUCCESS) {
        return fail(error, vkResultText("vkGetPhysicalDeviceImageFormatProperties(LUT)",
                                        support_result));
    }
    if (width > image_properties.maxExtent.width ||
        byte_size > image_properties.maxResourceSize) {
        return fail(error, "LUT dimensions exceed Vulkan image-format limits");
    }

    VkImageCreateInfo image_info{};
    image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image_info.imageType = VK_IMAGE_TYPE_1D;
    image_info.format = format;
    image_info.extent = VkExtent3D{width, 1, 1};
    image_info.mipLevels = 1;
    image_info.arrayLayers = 1;
    image_info.samples = VK_SAMPLE_COUNT_1_BIT;
    image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
    image_info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                       VK_IMAGE_USAGE_SAMPLED_BIT;
    image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VkResult result = vkCreateImage(context_->device(), &image_info, nullptr,
                                    &image.image);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateImage(LUT)", result));
    }

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(context_->device(), image.image, &requirements);
    std::uint32_t memory_type_index = UINT32_MAX;
    VkMemoryPropertyFlags memory_flags = 0;
    if (!findMemoryType(*context_, requirements.memoryTypeBits,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                        memory_type_index, memory_flags)) {
        return fail(error, "No device-local Vulkan memory type for LUT image");
    }

    VkMemoryAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memory_type_index;
    result = vkAllocateMemory(context_->device(), &allocation, nullptr,
                              &image.memory);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkAllocateMemory(LUT image)", result));
    }

    result = vkBindImageMemory(context_->device(), image.image, image.memory, 0);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkBindImageMemory(LUT image)", result));
    }

    VkImageViewCreateInfo view_info{};
    view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_info.image = image.image;
    view_info.viewType = VK_IMAGE_VIEW_TYPE_1D;
    view_info.format = format;
    view_info.components = VkComponentMapping{
        VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY
    };
    setColorSubresource(view_info.subresourceRange);

    result = vkCreateImageView(context_->device(), &view_info, nullptr,
                               &image.view);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateImageView(LUT)", result));
    }
    return true;
}

bool VulkanLutTextures::recordAndSubmit(VkBuffer deflection_staging,
                                        VkBuffer material_staging,
                                        std::string& error) {
    if (context_ == nullptr || deflection_.image == VK_NULL_HANDLE ||
        material_.image == VK_NULL_HANDLE) {
        return fail(error, "LUT upload requires both destination images");
    }

    VkCommandPool command_pool = VK_NULL_HANDLE;
    VkFence upload_fence = VK_NULL_HANDLE;
    bool queue_submitted = false;
    bool success = false;

    do {
        VkCommandPoolCreateInfo pool_info{};
        pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool_info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        pool_info.queueFamilyIndex = context_->graphicsQueueFamilyIndex();

        VkResult result = vkCreateCommandPool(context_->device(), &pool_info,
                                              nullptr, &command_pool);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateCommandPool(LUT upload)", result);
            break;
        }

        VkCommandBufferAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocation.commandPool = command_pool;
        allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocation.commandBufferCount = 1;

        VkCommandBuffer command_buffer = VK_NULL_HANDLE;
        result = vkAllocateCommandBuffers(context_->device(), &allocation,
                                          &command_buffer);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkAllocateCommandBuffers(LUT upload)", result);
            break;
        }

        VkCommandBufferBeginInfo begin{};
        begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        result = vkBeginCommandBuffer(command_buffer, &begin);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkBeginCommandBuffer(LUT upload)", result);
            break;
        }

        const std::array<VkImage, 2> images = {
            deflection_.image, material_.image
        };
        std::array<VkImageMemoryBarrier, 2> to_transfer{};
        for (std::size_t index = 0; index < to_transfer.size(); ++index) {
            VkImageMemoryBarrier& barrier = to_transfer[index];
            barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            barrier.srcAccessMask = 0;
            barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = images[index];
            setColorSubresource(barrier.subresourceRange);
        }
        vkCmdPipelineBarrier(command_buffer,
                             VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
                             0, nullptr, 0, nullptr,
                             static_cast<std::uint32_t>(to_transfer.size()),
                             to_transfer.data());

        const std::array<VkBuffer, 2> buffers = {
            deflection_staging, material_staging
        };
        const std::array<std::uint32_t, 2> widths = {
            deflection_count_, material_count_
        };
        for (std::size_t index = 0; index < images.size(); ++index) {
            VkBufferImageCopy copy{};
            copy.bufferOffset = 0;
            copy.bufferRowLength = 0;
            copy.bufferImageHeight = 0;
            copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            copy.imageSubresource.mipLevel = 0;
            copy.imageSubresource.baseArrayLayer = 0;
            copy.imageSubresource.layerCount = 1;
            copy.imageOffset = VkOffset3D{0, 0, 0};
            copy.imageExtent = VkExtent3D{widths[index], 1, 1};
            vkCmdCopyBufferToImage(command_buffer, buffers[index], images[index],
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        }

        std::array<VkImageMemoryBarrier, 2> to_shader{};
        for (std::size_t index = 0; index < to_shader.size(); ++index) {
            VkImageMemoryBarrier& barrier = to_shader[index];
            barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = images[index];
            setColorSubresource(barrier.subresourceRange);
        }
        vkCmdPipelineBarrier(command_buffer,
                             VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0,
                             0, nullptr, 0, nullptr,
                             static_cast<std::uint32_t>(to_shader.size()),
                             to_shader.data());

        result = vkEndCommandBuffer(command_buffer);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkEndCommandBuffer(LUT upload)", result);
            break;
        }

        VkFenceCreateInfo fence_info{};
        fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        result = vkCreateFence(context_->device(), &fence_info, nullptr,
                               &upload_fence);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkCreateFence(LUT upload)", result);
            break;
        }

        VkSubmitInfo submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &command_buffer;
        result = vkQueueSubmit(context_->graphicsQueue(), 1, &submit,
                               upload_fence);
        if (result != VK_SUCCESS) {
            error = vkResultText("vkQueueSubmit(LUT upload)", result);
            break;
        }
        queue_submitted = true;

        result = vkWaitForFences(context_->device(), 1, &upload_fence, VK_TRUE,
                                 std::numeric_limits<std::uint64_t>::max());
        if (result != VK_SUCCESS) {
            error = vkResultText("vkWaitForFences(LUT upload)", result);
            break;
        }
        success = true;
    } while (false);

    if (queue_submitted && !success) {
        (void)vkDeviceWaitIdle(context_->device());
    }
    if (upload_fence != VK_NULL_HANDLE) {
        vkDestroyFence(context_->device(), upload_fence, nullptr);
    }
    if (command_pool != VK_NULL_HANDLE) {
        vkDestroyCommandPool(context_->device(), command_pool, nullptr);
    }
    return success;
}

bool VulkanLutTextures::initialize(VulkanContext& context,
                                   const DeflectionLutData& deflection,
                                   const DiskMaterialLutData& material,
                                   std::string& error) {
    if (initialized() || context_ != nullptr) {
        return fail(error, "VulkanLutTextures is already initialized");
    }
    if (!context.initialized() || context.graphicsQueue() == VK_NULL_HANDLE ||
        context.graphicsQueueFamilyIndex() == UINT32_MAX) {
        return fail(error, "VulkanLutTextures requires an initialized graphics context");
    }
    if (deflection.version != 1 || material.version != 1 ||
        deflection.count < 16 || material.count < 16 ||
        deflection.samples.size() != deflection.count ||
        material.entries.size() != material.count) {
        return fail(error, "VulkanLutTextures received incomplete or unsupported CPU LUT data");
    }

    for (const float value : deflection.samples) {
        if (!std::isfinite(value) || value < 0.0F) {
            return fail(error, "Deflection LUT payload must be finite and nonnegative");
        }
    }
    for (const auto& entry : material.entries) {
        if (!std::all_of(entry.begin(), entry.end(), [](float value) {
                return std::isfinite(value) && value >= 0.0F;
            })) {
            return fail(error, "Disk material LUT payload must be finite and nonnegative");
        }
    }

    context_ = &context;
    deflection_count_ = deflection.count;
    material_count_ = material.count;

    static_assert(sizeof(std::array<float, 4>) == sizeof(float) * 4);
    const VkDeviceSize deflection_bytes =
        static_cast<VkDeviceSize>(deflection.samples.size() * sizeof(float));
    const VkDeviceSize material_bytes =
        static_cast<VkDeviceSize>(material.entries.size() * sizeof(std::array<float, 4>));

    if (!createImageResource(VK_FORMAT_R32_SFLOAT, deflection_count_,
                             deflection_bytes, deflection_, error) ||
        !createImageResource(VK_FORMAT_R32G32B32A32_SFLOAT, material_count_,
                             material_bytes, material_, error)) {
        shutdown();
        return false;
    }

    StagingBuffer deflection_staging;
    StagingBuffer material_staging;
    const auto deflection_span = std::span<const float>(
        deflection.samples.data(), deflection.samples.size());
    const auto material_span = std::span<const std::array<float, 4>>(
        material.entries.data(), material.entries.size());

    const bool staged =
        createStagingBuffer(context, deflection_span.data(), deflection_bytes,
                            deflection_staging, error) &&
        createStagingBuffer(context, material_span.data(), material_bytes,
                            material_staging, error);
    if (!staged) {
        destroyStagingBuffer(context.device(), deflection_staging);
        destroyStagingBuffer(context.device(), material_staging);
        shutdown();
        return false;
    }

    const bool uploaded = recordAndSubmit(deflection_staging.buffer,
                                          material_staging.buffer, error);
    destroyStagingBuffer(context.device(), deflection_staging);
    destroyStagingBuffer(context.device(), material_staging);
    if (!uploaded) {
        shutdown();
        return false;
    }

    VkSamplerCreateInfo sampler_info{};
    sampler_info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sampler_info.magFilter = VK_FILTER_NEAREST;
    sampler_info.minFilter = VK_FILTER_NEAREST;
    sampler_info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sampler_info.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler_info.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler_info.mipLodBias = 0.0F;
    sampler_info.anisotropyEnable = VK_FALSE;
    sampler_info.compareEnable = VK_FALSE;
    sampler_info.minLod = 0.0F;
    sampler_info.maxLod = 0.0F;
    sampler_info.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    sampler_info.unnormalizedCoordinates = VK_FALSE;

    const VkResult result = vkCreateSampler(context.device(), &sampler_info,
                                            nullptr, &sampler_);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkCreateSampler(LUT)", result);
        shutdown();
        return false;
    }

    error.clear();
    return true;
}

void VulkanLutTextures::shutdown() noexcept {
    if (context_ != nullptr && context_->device() != VK_NULL_HANDLE) {
        const VkDevice device = context_->device();
        if (sampler_ != VK_NULL_HANDLE) {
            vkDestroySampler(device, sampler_, nullptr);
        }
        if (deflection_.view != VK_NULL_HANDLE) {
            vkDestroyImageView(device, deflection_.view, nullptr);
        }
        if (material_.view != VK_NULL_HANDLE) {
            vkDestroyImageView(device, material_.view, nullptr);
        }
        if (deflection_.image != VK_NULL_HANDLE) {
            vkDestroyImage(device, deflection_.image, nullptr);
        }
        if (material_.image != VK_NULL_HANDLE) {
            vkDestroyImage(device, material_.image, nullptr);
        }
        if (deflection_.memory != VK_NULL_HANDLE) {
            vkFreeMemory(device, deflection_.memory, nullptr);
        }
        if (material_.memory != VK_NULL_HANDLE) {
            vkFreeMemory(device, material_.memory, nullptr);
        }
    }

    context_ = nullptr;
    deflection_ = {};
    material_ = {};
    sampler_ = VK_NULL_HANDLE;
    deflection_count_ = 0;
    material_count_ = 0;
}

}  // namespace gargantua::graphics
