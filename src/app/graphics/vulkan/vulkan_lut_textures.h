#ifndef GARGANTUA_VULKAN_LUT_TEXTURES_H
#define GARGANTUA_VULKAN_LUT_TEXTURES_H

#include "app/graphics/vulkan/lut_binary.h"
#include "app/graphics/vulkan/vulkan_context.h"

#include <cstdint>
#include <string>

namespace gargantua::graphics {

// Owns the two immutable 1D LUT images sampled by the future Scene Render pass.
// CPU files must already have passed decodeDeflectionLut/decodeDiskMaterialLut.
// This owner performs format checks, staging uploads and final shader-read layout
// transitions, but deliberately does not own descriptor sets or pipelines.
class VulkanLutTextures {
   public:
    VulkanLutTextures() = default;
    ~VulkanLutTextures();

    VulkanLutTextures(const VulkanLutTextures&) = delete;
    VulkanLutTextures& operator=(const VulkanLutTextures&) = delete;
    VulkanLutTextures(VulkanLutTextures&&) = delete;
    VulkanLutTextures& operator=(VulkanLutTextures&&) = delete;

    // Must be initialized before the first frame and shut down before VulkanContext.
    // Upload uses a one-time command buffer and waits for its fence before returning.
    bool initialize(VulkanContext& context,
                    const DeflectionLutData& deflection,
                    const DiskMaterialLutData& material,
                    std::string& error);
    void shutdown() noexcept;

    bool initialized() const noexcept {
        return context_ != nullptr && sampler_ != VK_NULL_HANDLE &&
               deflection_.view != VK_NULL_HANDLE &&
               material_.view != VK_NULL_HANDLE;
    }

    VkImage deflectionImage() const noexcept { return deflection_.image; }
    VkImageView deflectionImageView() const noexcept { return deflection_.view; }
    VkImage materialImage() const noexcept { return material_.image; }
    VkImageView materialImageView() const noexcept { return material_.view; }
    VkSampler sampler() const noexcept { return sampler_; }

    std::uint32_t deflectionCount() const noexcept { return deflection_count_; }
    std::uint32_t materialCount() const noexcept { return material_count_; }

   private:
    struct ImageResource {
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
    };

    bool createImageResource(VkFormat format, std::uint32_t width,
                             VkDeviceSize byte_size, ImageResource& image,
                             std::string& error);
    bool recordAndSubmit(VkBuffer deflection_staging,
                         VkBuffer material_staging,
                         std::string& error);

    VulkanContext* context_ = nullptr;  // Borrowed; must outlive this owner.
    ImageResource deflection_{};
    ImageResource material_{};
    VkSampler sampler_ = VK_NULL_HANDLE;
    std::uint32_t deflection_count_ = 0;
    std::uint32_t material_count_ = 0;
};

}  // namespace gargantua::graphics

#endif  // GARGANTUA_VULKAN_LUT_TEXTURES_H
