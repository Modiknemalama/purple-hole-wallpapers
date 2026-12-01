#ifndef GARGANTUA_VULKAN_POST_DESCRIPTORS_H
#define GARGANTUA_VULKAN_POST_DESCRIPTORS_H

#include "app/graphics/vulkan/vulkan_context.h"
#include "app/graphics/vulkan/vulkan_scene_render_targets.h"

#include <array>
#include <cstdint>
#include <string>

namespace gargantua::graphics {

// Owns one linear/clamp sampler and one descriptor set per frame slot. Each set
// samples the matching RGBA16F Scene Render target for the separate Post pass.
class VulkanPostDescriptors {
   public:
    static constexpr std::uint32_t kFramesInFlight =
        VulkanSceneRenderTargets::kFramesInFlight;

    VulkanPostDescriptors() = default;
    ~VulkanPostDescriptors();

    VulkanPostDescriptors(const VulkanPostDescriptors&) = delete;
    VulkanPostDescriptors& operator=(const VulkanPostDescriptors&) = delete;
    VulkanPostDescriptors(VulkanPostDescriptors&&) = delete;
    VulkanPostDescriptors& operator=(VulkanPostDescriptors&&) = delete;

    bool initialize(VulkanContext& context,
                    const VulkanSceneRenderTargets& scene_targets,
                    std::string& error);
    bool updateSceneTargets(const VulkanSceneRenderTargets& scene_targets,
                            std::string& error);
    void shutdown() noexcept;

    bool initialized() const noexcept {
        return context_ != nullptr && layout_ != VK_NULL_HANDLE &&
               pool_ != VK_NULL_HANDLE && sampler_ != VK_NULL_HANDLE &&
               sets_[0] != VK_NULL_HANDLE && sets_[1] != VK_NULL_HANDLE;
    }

    VkDescriptorSetLayout layout() const noexcept { return layout_; }
    VkDescriptorSet descriptorSet(std::uint32_t frame_slot) const noexcept {
        return frame_slot < kFramesInFlight ? sets_[frame_slot] : VK_NULL_HANDLE;
    }
    VkSampler sampler() const noexcept { return sampler_; }

   private:
    bool createSampler(std::string& error);
    bool createDescriptorLayout(std::string& error);
    bool createDescriptorPoolAndSets(std::string& error);

    VulkanContext* context_ = nullptr;  // Borrowed.
    VkSampler sampler_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout layout_ = VK_NULL_HANDLE;
    VkDescriptorPool pool_ = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, kFramesInFlight> sets_{};
};

}  // namespace gargantua::graphics

#endif  // GARGANTUA_VULKAN_POST_DESCRIPTORS_H
