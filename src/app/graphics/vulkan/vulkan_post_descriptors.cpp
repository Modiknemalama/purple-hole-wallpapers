#include "app/graphics/vulkan/vulkan_post_descriptors.h"

#include <array>
#include <cstdint>
#include <string>

namespace gargantua::graphics {
namespace {

bool fail(std::string& error, const std::string& message) {
    error = message;
    return false;
}

std::string vkResultText(const char* operation, VkResult result) {
    return std::string(operation) + " failed with VkResult " +
           std::to_string(static_cast<int>(result));
}

}  // namespace

VulkanPostDescriptors::~VulkanPostDescriptors() {
    shutdown();
}

bool VulkanPostDescriptors::createSampler(std::string& error) {
    VkSamplerCreateInfo sampler_info{};
    sampler_info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sampler_info.magFilter = VK_FILTER_LINEAR;
    sampler_info.minFilter = VK_FILTER_LINEAR;
    sampler_info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sampler_info.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler_info.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler_info.mipLodBias = 0.0F;
    sampler_info.anisotropyEnable = VK_FALSE;
    sampler_info.maxAnisotropy = 1.0F;
    sampler_info.compareEnable = VK_FALSE;
    sampler_info.compareOp = VK_COMPARE_OP_ALWAYS;
    sampler_info.minLod = 0.0F;
    sampler_info.maxLod = 0.0F;
    sampler_info.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
    sampler_info.unnormalizedCoordinates = VK_FALSE;

    const VkResult result =
        vkCreateSampler(context_->device(), &sampler_info, nullptr, &sampler_);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateSampler(Post)", result));
    }
    return true;
}

bool VulkanPostDescriptors::createDescriptorLayout(std::string& error) {
    VkDescriptorSetLayoutBinding binding{};
    binding.binding = 0;
    binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binding.descriptorCount = 1;
    binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layout_info{};
    layout_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layout_info.bindingCount = 1;
    layout_info.pBindings = &binding;

    const VkResult result = vkCreateDescriptorSetLayout(
        context_->device(), &layout_info, nullptr, &layout_);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateDescriptorSetLayout(Post)", result));
    }
    return true;
}

bool VulkanPostDescriptors::createDescriptorPoolAndSets(std::string& error) {
    VkDescriptorPoolSize pool_size{};
    pool_size.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    pool_size.descriptorCount = kFramesInFlight;

    VkDescriptorPoolCreateInfo pool_info{};
    pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool_info.maxSets = kFramesInFlight;
    pool_info.poolSizeCount = 1;
    pool_info.pPoolSizes = &pool_size;

    VkResult result = vkCreateDescriptorPool(context_->device(), &pool_info,
                                              nullptr, &pool_);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateDescriptorPool(Post)", result));
    }

    const std::array<VkDescriptorSetLayout, kFramesInFlight> layouts{layout_, layout_};
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = pool_;
    allocate.descriptorSetCount = kFramesInFlight;
    allocate.pSetLayouts = layouts.data();

    result = vkAllocateDescriptorSets(context_->device(), &allocate, sets_.data());
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkAllocateDescriptorSets(Post)", result));
    }
    return true;
}

bool VulkanPostDescriptors::initialize(
    VulkanContext& context, const VulkanSceneRenderTargets& scene_targets,
    std::string& error) {
    error.clear();
    if (context_ != nullptr) {
        return fail(error, "VulkanPostDescriptors is already initialized.");
    }
    if (!context.initialized() || !scene_targets.initialized()) {
        return fail(error, "Post descriptors require an initialized context and HDR targets.");
    }

    context_ = &context;
    if (!createSampler(error) ||
        !createDescriptorLayout(error) ||
        !createDescriptorPoolAndSets(error) ||
        !updateSceneTargets(scene_targets, error)) {
        shutdown();
        return false;
    }

    error.clear();
    return true;
}

bool VulkanPostDescriptors::updateSceneTargets(
    const VulkanSceneRenderTargets& scene_targets, std::string& error) {
    error.clear();
    if (!initialized()) {
        return fail(error, "VulkanPostDescriptors is not initialized.");
    }
    if (!scene_targets.initialized()) {
        return fail(error, "Cannot update Post descriptors from uninitialized HDR targets.");
    }
    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        if (scene_targets.imageView(slot) == VK_NULL_HANDLE) {
            return fail(error, "A Scene Render frame slot has no HDR image view.");
        }
    }

    const VkResult idle_result = vkDeviceWaitIdle(context_->device());
    if (idle_result != VK_SUCCESS) {
        return fail(error, vkResultText("vkDeviceWaitIdle(Post descriptor update)",
                                        idle_result));
    }

    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        const VkDescriptorImageInfo image_info{
            sampler_,
            scene_targets.imageView(slot),
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        };

        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = sets_[slot];
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo = &image_info;

        vkUpdateDescriptorSets(context_->device(), 1, &write, 0, nullptr);
    }

    error.clear();
    return true;
}

void VulkanPostDescriptors::shutdown() noexcept {
    if (context_ != nullptr && context_->device() != VK_NULL_HANDLE) {
        const VkDevice device = context_->device();
        if (pool_ != VK_NULL_HANDLE) {
            vkDestroyDescriptorPool(device, pool_, nullptr);
        }
        if (sampler_ != VK_NULL_HANDLE) {
            vkDestroySampler(device, sampler_, nullptr);
        }
        if (layout_ != VK_NULL_HANDLE) {
            vkDestroyDescriptorSetLayout(device, layout_, nullptr);
        }
    }

    context_ = nullptr;
    sampler_ = VK_NULL_HANDLE;
    layout_ = VK_NULL_HANDLE;
    pool_ = VK_NULL_HANDLE;
    sets_ = {};
}

}  // namespace gargantua::graphics
