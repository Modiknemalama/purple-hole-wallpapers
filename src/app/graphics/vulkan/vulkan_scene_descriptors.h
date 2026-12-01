#ifndef GARGANTUA_VULKAN_SCENE_DESCRIPTORS_H
#define GARGANTUA_VULKAN_SCENE_DESCRIPTORS_H

#include "app/graphics/vulkan/scene_render_ubo.h"
#include "app/graphics/vulkan/vulkan_context.h"
#include "app/graphics/vulkan/vulkan_lut_textures.h"

#include <array>
#include <cstdint>
#include <string>

namespace gargantua::graphics {

// Fixed descriptor contract for the analytic Scene Render pass:
//   set 0, binding 0: per-frame SceneRenderUniforms UBO
//   set 0, binding 1: deflection sampler1D (R32_SFLOAT)
//   set 0, binding 2: disk material sampler1D (R32G32B32A32_SFLOAT)
//
// The owner borrows VulkanContext and VulkanLutTextures. Destroy this owner
// before the LUT images/context. Call updateUniforms only after the matching
// frame-slot fence has signaled; each in-flight slot has a separate UBO/set.
class VulkanSceneDescriptors {
   public:
    static constexpr std::uint32_t kFramesInFlight = 2;

    VulkanSceneDescriptors() = default;
    ~VulkanSceneDescriptors();

    VulkanSceneDescriptors(const VulkanSceneDescriptors&) = delete;
    VulkanSceneDescriptors& operator=(const VulkanSceneDescriptors&) = delete;
    VulkanSceneDescriptors(VulkanSceneDescriptors&&) = delete;
    VulkanSceneDescriptors& operator=(VulkanSceneDescriptors&&) = delete;

    bool initialize(VulkanContext& context, const VulkanLutTextures& lut_textures,
                    std::string& error);
    bool updateUniforms(std::uint32_t frame_slot,
                        const SceneRenderUniforms& uniforms,
                        std::string& error);
    void shutdown() noexcept;

    bool initialized() const noexcept {
        return context_ != nullptr && layout_ != VK_NULL_HANDLE &&
               pool_ != VK_NULL_HANDLE && sets_[0] != VK_NULL_HANDLE &&
               sets_[1] != VK_NULL_HANDLE;
    }

    VkDescriptorSetLayout layout() const noexcept { return layout_; }
    VkDescriptorSet descriptorSet(std::uint32_t frame_slot) const noexcept {
        return frame_slot < kFramesInFlight ? sets_[frame_slot] : VK_NULL_HANDLE;
    }
    VkBuffer uniformBuffer(std::uint32_t frame_slot) const noexcept {
        return frame_slot < kFramesInFlight ? uniform_buffers_[frame_slot] : VK_NULL_HANDLE;
    }

   private:
    struct UniformResource {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        void* mapped = nullptr;
        VkDeviceSize allocation_size = 0;
        bool host_coherent = false;
    };

    bool createUniformResource(UniformResource& resource, std::string& error);
    bool createDescriptorLayout(std::string& error);
    bool createDescriptorPoolAndSets(const VulkanLutTextures& lut_textures,
                                     std::string& error);
    bool uniformsAreFinite(const SceneRenderUniforms& uniforms) const noexcept;

    VulkanContext* context_ = nullptr;  // Borrowed.
    VkDescriptorSetLayout layout_ = VK_NULL_HANDLE;
    VkDescriptorPool pool_ = VK_NULL_HANDLE;
    std::array<UniformResource, kFramesInFlight> uniform_resources_{};
    std::array<VkBuffer, kFramesInFlight> uniform_buffers_{};
    std::array<VkDescriptorSet, kFramesInFlight> sets_{};
};

}  // namespace gargantua::graphics

#endif  // GARGANTUA_VULKAN_SCENE_DESCRIPTORS_H
