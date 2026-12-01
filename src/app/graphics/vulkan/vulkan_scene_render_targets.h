#ifndef GARGANTUA_VULKAN_SCENE_RENDER_TARGETS_H
#define GARGANTUA_VULKAN_SCENE_RENDER_TARGETS_H

#include "app/graphics/vulkan/vulkan_context.h"

#include <array>
#include <cstdint>
#include <string>

namespace gargantua::graphics {

// Owns one linear HDR scene-color image per frame slot. Each image is rendered
// as RGBA16F and leaves the Scene Render pass in SHADER_READ_ONLY_OPTIMAL so a
// later, separate Post pass can sample it. This owner does not create pipelines
// or descriptor sets and borrows VulkanContext.
class VulkanSceneRenderTargets {
   public:
    static constexpr std::uint32_t kFramesInFlight = 2;
    static constexpr std::uint32_t kDefaultRenderScalePercent = 55;
    static constexpr std::uint32_t kRenderScalePercent = kDefaultRenderScalePercent;
    static constexpr VkFormat kFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

    VulkanSceneRenderTargets() = default;
    ~VulkanSceneRenderTargets();

    VulkanSceneRenderTargets(const VulkanSceneRenderTargets&) = delete;
    VulkanSceneRenderTargets& operator=(const VulkanSceneRenderTargets&) = delete;
    VulkanSceneRenderTargets(VulkanSceneRenderTargets&&) = delete;
    VulkanSceneRenderTargets& operator=(VulkanSceneRenderTargets&&) = delete;

    // output_extent is the drawable/swapchain extent. Scale each axis by the
    // requested percentage, round to the nearest pixel, then round odd results
    // upward to an even value. A single-pixel output remains 1x1.
    bool initialize(VulkanContext& context, VkExtent2D output_extent,
                    std::string& error,
                    std::uint32_t render_scale_percent = kDefaultRenderScalePercent);

    // Recreates targets after a real output-size change. This rare path waits
    // for the device to become idle before retiring old images/framebuffers.
    // Zero-sized/minimized extents must be deferred by the caller.
    bool resize(VkExtent2D output_extent, std::string& error);
    void shutdown() noexcept;

    bool initialized() const noexcept {
        return context_ != nullptr && render_pass_ != VK_NULL_HANDLE &&
               frame_targets_[0].framebuffer != VK_NULL_HANDLE &&
               frame_targets_[1].framebuffer != VK_NULL_HANDLE;
    }

    static VkExtent2D sceneExtentForOutput(
        VkExtent2D output_extent,
        std::uint32_t render_scale_percent = kDefaultRenderScalePercent) noexcept;

    VkExtent2D outputExtent() const noexcept { return output_extent_; }
    VkExtent2D extent() const noexcept { return scene_extent_; }
    std::uint32_t renderScalePercent() const noexcept { return render_scale_percent_; }
    VkFormat format() const noexcept { return kFormat; }
    VkRenderPass renderPass() const noexcept { return render_pass_; }

    VkImage image(std::uint32_t frame_slot) const noexcept;
    VkImageView imageView(std::uint32_t frame_slot) const noexcept;
    VkFramebuffer framebuffer(std::uint32_t frame_slot) const noexcept;

   private:
    struct FrameTarget {
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
        VkFramebuffer framebuffer = VK_NULL_HANDLE;
    };

    bool validateFormatSupport(VkExtent2D extent, std::string& error) const;
    bool createRenderPass(std::string& error);
    bool createFrameTarget(FrameTarget& target, std::string& error);
    bool createFrameTargets(std::string& error);
    void destroyFrameTargets() noexcept;

    VulkanContext* context_ = nullptr;  // Borrowed; must outlive this owner.
    VkExtent2D output_extent_{};
    VkExtent2D scene_extent_{};
    std::uint32_t render_scale_percent_ = kDefaultRenderScalePercent;
    VkRenderPass render_pass_ = VK_NULL_HANDLE;
    std::array<FrameTarget, kFramesInFlight> frame_targets_{};
};

}  // namespace gargantua::graphics

#endif  // GARGANTUA_VULKAN_SCENE_RENDER_TARGETS_H
