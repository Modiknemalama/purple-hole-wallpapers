#ifndef GARGANTUA_VULKAN_SCENE_PROBE_PIPELINE_H
#define GARGANTUA_VULKAN_SCENE_PROBE_PIPELINE_H

#include "app/graphics/vulkan/vulkan_context.h"

#include <string>

namespace gargantua::graphics {

// Diagnostic-only fullscreen graphics pipeline. It can be instantiated for the
// Scene Render diagnostic shader or the separate Post diagnostic shader. The supplied
// render pass and descriptor-set layout are borrowed; the owner creates only pipeline
// and layout objects compatible with those external resources.
class VulkanSceneProbePipeline {
   public:
    VulkanSceneProbePipeline() = default;
    ~VulkanSceneProbePipeline();

    VulkanSceneProbePipeline(const VulkanSceneProbePipeline&) = delete;
    VulkanSceneProbePipeline& operator=(const VulkanSceneProbePipeline&) = delete;
    VulkanSceneProbePipeline(VulkanSceneProbePipeline&&) = delete;
    VulkanSceneProbePipeline& operator=(VulkanSceneProbePipeline&&) = delete;

    bool initialize(VulkanContext& context, VkRenderPass compatible_render_pass,
                    VkDescriptorSetLayout descriptor_set_layout,
                    const std::string& vertex_spirv_path,
                    const std::string& fragment_spirv_path,
                    std::string& error);
    void shutdown() noexcept;

    bool initialized() const noexcept {
        return context_ != nullptr && pipeline_layout_ != VK_NULL_HANDLE &&
               pipeline_ != VK_NULL_HANDLE;
    }
    VkPipeline pipeline() const noexcept { return pipeline_; }
    VkPipelineLayout pipelineLayout() const noexcept { return pipeline_layout_; }

   private:
    VulkanContext* context_ = nullptr;  // Borrowed.
    VkPipelineLayout pipeline_layout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;
};

}  // namespace gargantua::graphics

#endif  // GARGANTUA_VULKAN_SCENE_PROBE_PIPELINE_H
