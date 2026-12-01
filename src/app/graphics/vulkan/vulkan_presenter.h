#ifndef GARGANTUA_VULKAN_PRESENTER_H
#define GARGANTUA_VULKAN_PRESENTER_H

#include "app/graphics/vulkan/vulkan_context.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace gargantua::graphics {

class VulkanSceneRenderTargets;

// A deliberately small swapchain presenter. It owns swapchain-dependent resources and
// two frame slots, but borrows VulkanContext (which in turn borrows the Xlib window).
// Clear-only is the default path; an explicitly configured diagnostic Scene->HDR->Post
// path with per-pass timestamps is also available. Neither path is wired into main.cpp yet.
class VulkanPresenter {
   public:
    static constexpr std::uint32_t kFramesInFlight = 2;

    VulkanPresenter() = default;
    ~VulkanPresenter();

    VulkanPresenter(const VulkanPresenter&) = delete;
    VulkanPresenter& operator=(const VulkanPresenter&) = delete;
    VulkanPresenter(VulkanPresenter&&) = delete;
    VulkanPresenter& operator=(VulkanPresenter&&) = delete;

    struct GpuTimestampSample {
        std::uint64_t frame = 0;
        double scene_ms = 0.0;
        double post_ms = 0.0;
    };

    bool initialize(VulkanContext& context, std::uint32_t width, std::uint32_t height,
                    std::string& error, bool enable_gpu_timestamps = false);
    bool drainGpuTimestampSamples(std::vector<GpuTimestampSample>& samples,
                                  std::string& error);
    bool gpuTimestampsEnabled() const noexcept { return gpu_timestamps_enabled_; }
    bool drawFrame(std::uint32_t width, std::uint32_t height, bool& presented,
                   std::string& error);
    void notifyResize(const char* reason = "X11 surface changed") noexcept;
    bool setDiagnosticPipeline(
        VkPipeline pipeline, VkPipelineLayout pipeline_layout,
        const std::array<VkDescriptorSet, kFramesInFlight>& descriptor_sets,
        std::string& error);
    bool setDiagnosticTwoPassPipelines(
        const VulkanSceneRenderTargets& scene_targets,
        VkPipeline scene_pipeline, VkPipelineLayout scene_pipeline_layout,
        const std::array<VkDescriptorSet, kFramesInFlight>& scene_descriptor_sets,
        VkPipeline post_pipeline, VkPipelineLayout post_pipeline_layout,
        const std::array<VkDescriptorSet, kFramesInFlight>& post_descriptor_sets,
        std::string& error);
    void clearDiagnosticPipeline() noexcept;
    void shutdown() noexcept;

    std::uint64_t presentedFrameCount() const noexcept { return presented_frames_; }
    std::uint64_t swapchainRecreationCount() const noexcept { return swapchain_recreations_; }
    VkExtent2D extent() const noexcept { return extent_; }
    VkFormat format() const noexcept { return surface_format_; }
    VkRenderPass renderPass() const noexcept { return render_pass_; }
    bool paused() const noexcept { return paused_; }

   private:
    struct FrameSlot {
        VkCommandBuffer command_buffer = VK_NULL_HANDLE;
        VkSemaphore image_available = VK_NULL_HANDLE;
        VkFence in_flight = VK_NULL_HANDLE;
        VkQueryPool timestamp_pool = VK_NULL_HANDLE;
        bool timestamp_pending = false;
        bool timestamp_recorded = false;
        std::uint64_t timestamp_frame = 0;
    };

    bool createFrameResources(std::string& error);
    bool recreateSwapchain(std::uint32_t width, std::uint32_t height, std::string& error);
    bool createSwapchainDependents(std::string& error);
    bool createImageViews(std::string& error);
    bool createRenderPass(std::string& error);
    bool createFramebuffers(std::string& error);
    bool createPresentSemaphores(std::string& error);
    bool createPresentFences(std::string& error);
    bool waitForPresentFence(std::uint32_t image_index, std::string& error);
    bool waitForAllPresentFences(std::string& error);
    bool recordClear(VkCommandBuffer command_buffer, std::uint32_t image_index,
                     std::string& error);
    bool collectGpuTimestamps(FrameSlot& frame, std::string& error);
    void destroySwapchainDependents() noexcept;
    void destroyFrameResources() noexcept;

    VulkanContext* context_ = nullptr;  // Borrowed.
    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    VkFormat surface_format_ = VK_FORMAT_UNDEFINED;
    VkExtent2D extent_{};
    VkRenderPass render_pass_ = VK_NULL_HANDLE;
    VkPipeline diagnostic_pipeline_ = VK_NULL_HANDLE;          // Borrowed.
    VkPipelineLayout diagnostic_pipeline_layout_ = VK_NULL_HANDLE;  // Borrowed.
    std::array<VkDescriptorSet, kFramesInFlight> diagnostic_descriptor_sets_{};
    VkFormat diagnostic_pipeline_format_ = VK_FORMAT_UNDEFINED;
    const VulkanSceneRenderTargets* diagnostic_scene_targets_ = nullptr;  // Borrowed.
    VkPipeline diagnostic_scene_pipeline_ = VK_NULL_HANDLE;               // Borrowed.
    VkPipelineLayout diagnostic_scene_pipeline_layout_ = VK_NULL_HANDLE;  // Borrowed.
    std::array<VkDescriptorSet, kFramesInFlight> diagnostic_scene_descriptor_sets_{};
    VkPipeline diagnostic_post_pipeline_ = VK_NULL_HANDLE;                // Borrowed.
    VkPipelineLayout diagnostic_post_pipeline_layout_ = VK_NULL_HANDLE;   // Borrowed.
    std::array<VkDescriptorSet, kFramesInFlight> diagnostic_post_descriptor_sets_{};
    VkCommandPool command_pool_ = VK_NULL_HANDLE;
    std::array<FrameSlot, kFramesInFlight> frames_{};
    std::vector<VkImage> swapchain_images_;
    std::vector<VkImageView> image_views_;
    std::vector<VkFramebuffer> framebuffers_;
    // Present wait semaphores follow swapchain image indices, not frame-slot indices.
    std::vector<VkSemaphore> render_finished_;
    std::vector<VkFence> present_fences_;
    std::vector<std::uint8_t> present_fence_pending_;
    std::vector<VkFence> images_in_flight_;
    std::uint32_t current_frame_ = 0;
    std::uint64_t presented_frames_ = 0;
    std::uint64_t swapchain_recreations_ = 0;
    std::uint64_t timestamp_frame_counter_ = 0;
    std::vector<GpuTimestampSample> gpu_timestamp_samples_;
    bool gpu_timestamps_enabled_ = false;
    bool initialized_ = false;
    bool swapchain_dirty_ = true;
    bool paused_ = false;
    std::string resize_reason_ = "initial creation";
};

}  // namespace gargantua::graphics

#endif  // GARGANTUA_VULKAN_PRESENTER_H
