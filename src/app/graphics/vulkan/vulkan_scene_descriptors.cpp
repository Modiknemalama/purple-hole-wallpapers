#include "app/graphics/vulkan/vulkan_scene_descriptors.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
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

bool findHostVisibleMemoryType(const VulkanContext& context,
                               std::uint32_t type_bits,
                               std::uint32_t& memory_type_index,
                               bool& host_coherent) {
    VkPhysicalDeviceMemoryProperties properties{};
    vkGetPhysicalDeviceMemoryProperties(context.physicalDevice(), &properties);

    std::uint32_t fallback_index = UINT32_MAX;
    for (std::uint32_t index = 0; index < properties.memoryTypeCount; ++index) {
        if ((type_bits & (1U << index)) == 0U) {
            continue;
        }
        const VkMemoryPropertyFlags flags =
            properties.memoryTypes[index].propertyFlags;
        if ((flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) == 0U) {
            continue;
        }
        if ((flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0U) {
            memory_type_index = index;
            host_coherent = true;
            return true;
        }
        if (fallback_index == UINT32_MAX) {
            fallback_index = index;
        }
    }

    if (fallback_index == UINT32_MAX) {
        return false;
    }
    memory_type_index = fallback_index;
    host_coherent = false;
    return true;
}

void destroyUniformResource(VkDevice device,
                            VulkanSceneDescriptors::UniformResource& resource) = delete;

}  // namespace

VulkanSceneDescriptors::~VulkanSceneDescriptors() {
    shutdown();
}

bool VulkanSceneDescriptors::uniformsAreFinite(
    const SceneRenderUniforms& uniforms) const noexcept {
    const auto finite_array = [](const std::array<float, 4>& values) {
        return std::all_of(values.begin(), values.end(),
                           [](float value) { return std::isfinite(value); });
    };
    return finite_array(uniforms.camera_position_mass) &&
           finite_array(uniforms.lens_domain) &&
           finite_array(uniforms.lut_domain) &&
           finite_array(uniforms.viewport_phase) &&
           finite_array(uniforms.screen_transform);
}

bool VulkanSceneDescriptors::createUniformResource(UniformResource& resource,
                                                    std::string& error) {
    VkBufferCreateInfo buffer_info{};
    buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffer_info.size = sizeof(SceneRenderUniforms);
    buffer_info.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
    buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkResult result = vkCreateBuffer(context_->device(), &buffer_info, nullptr,
                                     &resource.buffer);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateBuffer(SceneRender UBO)", result));
    }

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(context_->device(), resource.buffer, &requirements);

    std::uint32_t memory_type_index = UINT32_MAX;
    if (!findHostVisibleMemoryType(*context_, requirements.memoryTypeBits,
                                   memory_type_index, resource.host_coherent)) {
        return fail(error, "No host-visible Vulkan memory type for Scene Render UBO");
    }

    VkMemoryAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memory_type_index;
    result = vkAllocateMemory(context_->device(), &allocation, nullptr,
                              &resource.memory);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkAllocateMemory(SceneRender UBO)", result));
    }
    resource.allocation_size = requirements.size;

    result = vkBindBufferMemory(context_->device(), resource.buffer,
                                resource.memory, 0);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkBindBufferMemory(SceneRender UBO)", result));
    }

    result = vkMapMemory(context_->device(), resource.memory, 0, VK_WHOLE_SIZE,
                         0, &resource.mapped);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkMapMemory(SceneRender UBO)", result));
    }
    std::memset(resource.mapped, 0, sizeof(SceneRenderUniforms));
    if (!resource.host_coherent) {
        VkMappedMemoryRange range{};
        range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
        range.memory = resource.memory;
        range.offset = 0;
        range.size = VK_WHOLE_SIZE;
        result = vkFlushMappedMemoryRanges(context_->device(), 1, &range);
        if (result != VK_SUCCESS) {
            return fail(error, vkResultText("vkFlushMappedMemoryRanges(SceneRender UBO)", result));
        }
    }
    return true;
}

bool VulkanSceneDescriptors::createDescriptorLayout(std::string& error) {
    std::array<VkDescriptorSetLayoutBinding, 3> bindings{};

    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    bindings[1].binding = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    bindings[2].binding = 2;
    bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    bindings[2].descriptorCount = 1;
    bindings[2].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layout_info{};
    layout_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layout_info.bindingCount = static_cast<std::uint32_t>(bindings.size());
    layout_info.pBindings = bindings.data();

    const VkResult result = vkCreateDescriptorSetLayout(
        context_->device(), &layout_info, nullptr, &layout_);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateDescriptorSetLayout(SceneRender)", result));
    }
    return true;
}

bool VulkanSceneDescriptors::createDescriptorPoolAndSets(
    const VulkanLutTextures& lut_textures, std::string& error) {
    std::array<VkDescriptorPoolSize, 2> pool_sizes{};
    pool_sizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    pool_sizes[0].descriptorCount = kFramesInFlight;
    pool_sizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    pool_sizes[1].descriptorCount = kFramesInFlight * 2U;

    VkDescriptorPoolCreateInfo pool_info{};
    pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool_info.maxSets = kFramesInFlight;
    pool_info.poolSizeCount = static_cast<std::uint32_t>(pool_sizes.size());
    pool_info.pPoolSizes = pool_sizes.data();

    VkResult result = vkCreateDescriptorPool(context_->device(), &pool_info,
                                             nullptr, &pool_);
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkCreateDescriptorPool(SceneRender)", result));
    }

    const std::array<VkDescriptorSetLayout, kFramesInFlight> layouts{
        layout_, layout_
    };
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = pool_;
    allocate.descriptorSetCount = kFramesInFlight;
    allocate.pSetLayouts = layouts.data();
    result = vkAllocateDescriptorSets(context_->device(), &allocate, sets_.data());
    if (result != VK_SUCCESS) {
        return fail(error, vkResultText("vkAllocateDescriptorSets(SceneRender)", result));
    }

    const VkDescriptorImageInfo deflection_image{
        lut_textures.sampler(), lut_textures.deflectionImageView(),
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    };
    const VkDescriptorImageInfo material_image{
        lut_textures.sampler(), lut_textures.materialImageView(),
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    };

    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        const VkDescriptorBufferInfo buffer_info{
            uniform_resources_[slot].buffer, 0, sizeof(SceneRenderUniforms)
        };
        std::array<VkWriteDescriptorSet, 3> writes{};
        writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[0].dstSet = sets_[slot];
        writes[0].dstBinding = 0;
        writes[0].descriptorCount = 1;
        writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        writes[0].pBufferInfo = &buffer_info;

        writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[1].dstSet = sets_[slot];
        writes[1].dstBinding = 1;
        writes[1].descriptorCount = 1;
        writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[1].pImageInfo = &deflection_image;

        writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[2].dstSet = sets_[slot];
        writes[2].dstBinding = 2;
        writes[2].descriptorCount = 1;
        writes[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[2].pImageInfo = &material_image;

        vkUpdateDescriptorSets(context_->device(),
                               static_cast<std::uint32_t>(writes.size()),
                               writes.data(), 0, nullptr);
    }
    return true;
}

bool VulkanSceneDescriptors::initialize(VulkanContext& context,
                                        const VulkanLutTextures& lut_textures,
                                        std::string& error) {
    if (context_ != nullptr) {
        return fail(error, "VulkanSceneDescriptors is already initialized");
    }
    if (!context.initialized() || !lut_textures.initialized()) {
        return fail(error, "Scene descriptors require an initialized context and LUT textures");
    }

    context_ = &context;
    if (!createDescriptorLayout(error)) {
        shutdown();
        return false;
    }
    for (auto& resource : uniform_resources_) {
        if (!createUniformResource(resource, error)) {
            shutdown();
            return false;
        }
    }
    for (std::uint32_t slot = 0; slot < kFramesInFlight; ++slot) {
        uniform_buffers_[slot] = uniform_resources_[slot].buffer;
    }
    if (!createDescriptorPoolAndSets(lut_textures, error)) {
        shutdown();
        return false;
    }

    error.clear();
    return true;
}

bool VulkanSceneDescriptors::updateUniforms(std::uint32_t frame_slot,
                                             const SceneRenderUniforms& uniforms,
                                             std::string& error) {
    if (!initialized()) {
        return fail(error, "VulkanSceneDescriptors is not initialized");
    }
    if (frame_slot >= kFramesInFlight) {
        return fail(error, "Scene Render frame slot is out of range");
    }
    if (!uniformsAreFinite(uniforms)) {
        return fail(error, "Scene Render UBO contains a non-finite value");
    }

    UniformResource& resource = uniform_resources_[frame_slot];
    std::memcpy(resource.mapped, &uniforms, sizeof(uniforms));
    if (!resource.host_coherent) {
        VkMappedMemoryRange range{};
        range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
        range.memory = resource.memory;
        range.offset = 0;
        range.size = VK_WHOLE_SIZE;
        const VkResult result = vkFlushMappedMemoryRanges(context_->device(),
                                                          1, &range);
        if (result != VK_SUCCESS) {
            return fail(error, vkResultText("vkFlushMappedMemoryRanges(SceneRender update)", result));
        }
    }
    error.clear();
    return true;
}

void VulkanSceneDescriptors::shutdown() noexcept {
    if (context_ != nullptr && context_->device() != VK_NULL_HANDLE) {
        const VkDevice device = context_->device();
        if (pool_ != VK_NULL_HANDLE) {
            vkDestroyDescriptorPool(device, pool_, nullptr);
        }
        for (auto& resource : uniform_resources_) {
            if (resource.mapped != nullptr && resource.memory != VK_NULL_HANDLE) {
                vkUnmapMemory(device, resource.memory);
            }
            if (resource.buffer != VK_NULL_HANDLE) {
                vkDestroyBuffer(device, resource.buffer, nullptr);
            }
            if (resource.memory != VK_NULL_HANDLE) {
                vkFreeMemory(device, resource.memory, nullptr);
            }
        }
        if (layout_ != VK_NULL_HANDLE) {
            vkDestroyDescriptorSetLayout(device, layout_, nullptr);
        }
    }

    context_ = nullptr;
    layout_ = VK_NULL_HANDLE;
    pool_ = VK_NULL_HANDLE;
    uniform_resources_ = {};
    uniform_buffers_ = {};
    sets_ = {};
}

}  // namespace gargantua::graphics
