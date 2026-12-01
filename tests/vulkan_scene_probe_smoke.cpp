#include "app/graphics/vulkan/lut_binary.h"
#include "app/graphics/vulkan/scene_render_ubo.h"
#include "app/graphics/vulkan/vulkan_context.h"
#include "app/graphics/vulkan/vulkan_lut_textures.h"
#include "app/graphics/vulkan/vulkan_scene_descriptors.h"
#include "app/graphics/vulkan/vulkan_scene_probe_pipeline.h"
#include "app/graphics/vulkan/vulkan_scene_render_targets.h"
#include "app/graphics/vulkan/vulkan_presenter.h"
#include "app/platform/x11_platform/xlib_platform.h"

#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string>
#include <system_error>
#include <thread>

namespace {

using gargantua::graphics::DeflectionLutData;
using gargantua::graphics::DiskMaterialLutData;
using gargantua::graphics::SceneRenderUniforms;
using gargantua::graphics::VulkanContext;
using gargantua::graphics::VulkanLutTextures;
using gargantua::graphics::VulkanPresenter;
using gargantua::graphics::VulkanSceneDescriptors;
using gargantua::graphics::VulkanSceneProbePipeline;
using gargantua::graphics::VulkanSceneRenderTargets;

static_assert(VulkanPresenter::kFramesInFlight ==
              VulkanSceneRenderTargets::kFramesInFlight);
using gargantua::platform::Event;
using gargantua::platform::EventType;
using gargantua::platform::XlibPlatform;

bool renderSceneTargetsOnce(VulkanContext& context,
                            const VulkanSceneRenderTargets& targets,
                            std::string& error) {
    if (!targets.initialized()) {
        error = "Cannot execute Scene Render passes before targets are initialized.";
        return false;
    }

    VkCommandPool command_pool = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    bool submitted = false;
    auto cleanup = [&]() {
        if (submitted) (void)vkDeviceWaitIdle(context.device());
        if (fence != VK_NULL_HANDLE) vkDestroyFence(context.device(), fence, nullptr);
        if (command_pool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(context.device(), command_pool, nullptr);
        }
    };

    VkCommandPoolCreateInfo pool_info{};
    pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    pool_info.queueFamilyIndex = context.graphicsQueueFamilyIndex();
    VkResult result = vkCreateCommandPool(context.device(), &pool_info, nullptr,
                                          &command_pool);
    if (result != VK_SUCCESS) {
        error = "vkCreateCommandPool(Scene targets) failed with VkResult " +
                std::to_string(static_cast<int>(result));
        cleanup();
        return false;
    }

    VkCommandBuffer command_buffer = VK_NULL_HANDLE;
    VkCommandBufferAllocateInfo allocate_info{};
    allocate_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocate_info.commandPool = command_pool;
    allocate_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocate_info.commandBufferCount = 1;
    result = vkAllocateCommandBuffers(context.device(), &allocate_info, &command_buffer);
    if (result != VK_SUCCESS) {
        error = "vkAllocateCommandBuffers(Scene targets) failed with VkResult " +
                std::to_string(static_cast<int>(result));
        cleanup();
        return false;
    }

    VkCommandBufferBeginInfo begin_info{};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    result = vkBeginCommandBuffer(command_buffer, &begin_info);
    if (result != VK_SUCCESS) {
        error = "vkBeginCommandBuffer(Scene targets) failed with VkResult " +
                std::to_string(static_cast<int>(result));
        cleanup();
        return false;
    }

    const VkExtent2D extent = targets.extent();
    for (std::uint32_t slot = 0; slot < VulkanSceneRenderTargets::kFramesInFlight; ++slot) {
        if (targets.framebuffer(slot) == VK_NULL_HANDLE ||
            targets.image(slot) == VK_NULL_HANDLE ||
            targets.imageView(slot) == VK_NULL_HANDLE) {
            error = "A Scene Render frame slot has an incomplete HDR target.";
            cleanup();
            return false;
        }

        VkClearValue clear{};
        clear.color.float32[0] = 0.035F;
        clear.color.float32[1] = 0.012F;
        clear.color.float32[2] = 0.085F;
        clear.color.float32[3] = 1.0F;

        VkRenderPassBeginInfo render_begin{};
        render_begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        render_begin.renderPass = targets.renderPass();
        render_begin.framebuffer = targets.framebuffer(slot);
        render_begin.renderArea.offset = {0, 0};
        render_begin.renderArea.extent = extent;
        render_begin.clearValueCount = 1;
        render_begin.pClearValues = &clear;

        vkCmdBeginRenderPass(command_buffer, &render_begin, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdEndRenderPass(command_buffer);
    }

    result = vkEndCommandBuffer(command_buffer);
    if (result != VK_SUCCESS) {
        error = "vkEndCommandBuffer(Scene targets) failed with VkResult " +
                std::to_string(static_cast<int>(result));
        cleanup();
        return false;
    }

    VkFenceCreateInfo fence_info{};
    fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    result = vkCreateFence(context.device(), &fence_info, nullptr, &fence);
    if (result != VK_SUCCESS) {
        error = "vkCreateFence(Scene targets) failed with VkResult " +
                std::to_string(static_cast<int>(result));
        cleanup();
        return false;
    }

    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &command_buffer;
    result = vkQueueSubmit(context.graphicsQueue(), 1, &submit, fence);
    if (result != VK_SUCCESS) {
        error = "vkQueueSubmit(Scene targets) failed with VkResult " +
                std::to_string(static_cast<int>(result));
        cleanup();
        return false;
    }
    submitted = true;

    result = vkWaitForFences(context.device(), 1, &fence, VK_TRUE, UINT64_MAX);
    if (result != VK_SUCCESS) {
        error = "vkWaitForFences(Scene targets) failed with VkResult " +
                std::to_string(static_cast<int>(result));
        cleanup();
        return false;
    }

    submitted = false;
    cleanup();
    error.clear();
    return true;
}

struct Options {
    std::uint32_t seconds = 0;
    std::string output_name;
    std::string vertex_spirv;
    std::string fragment_spirv;
};

bool parseOptions(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--seconds" || argument == "--output" ||
            argument == "--vert-spv" || argument == "--frag-spv") {
            if (++i >= argc || argv[i][0] == '\0') {
                std::cerr << "Missing value for " << argument << ".\n";
                return false;
            }
            const std::string value = argv[i];
            if (argument == "--seconds") {
                std::uint32_t seconds = 0;
                const auto parsed =
                    std::from_chars(value.data(), value.data() + value.size(), seconds);
                if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() ||
                    seconds < 1 || seconds > 300) {
                    std::cerr << "--seconds must be an integer from 1 through 300.\n";
                    return false;
                }
                options.seconds = seconds;
            } else if (argument == "--output") {
                options.output_name = value;
            } else if (argument == "--vert-spv") {
                options.vertex_spirv = value;
            } else {
                options.fragment_spirv = value;
            }
            continue;
        }
        std::cerr << "Unknown argument: " << argument << '\n';
        return false;
    }

    if (options.seconds == 0 || options.vertex_spirv.empty() ||
        options.fragment_spirv.empty()) {
        std::cerr << "Usage: " << argv[0]
                  << " --seconds 1..300 [--output XRANDR_OUTPUT]"
                     " --vert-spv VERT_SPV --frag-spv FRAG_SPV\n";
        return false;
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parseOptions(argc, argv, options)) return 2;

    XlibPlatform platform;
    VulkanContext vulkan;
    VulkanLutTextures lut_textures;
    VulkanSceneDescriptors scene_descriptors;
    VulkanPresenter presenter;
    VulkanSceneRenderTargets scene_targets;
    VulkanSceneProbePipeline scene_probe;

    auto cleanup = [&](bool success) {
        VkResult idle_result = VK_SUCCESS;
        if (vulkan.initialized()) {
            idle_result = vkDeviceWaitIdle(vulkan.device());
            if (idle_result != VK_SUCCESS) {
                std::cerr << "[FAIL] vkDeviceWaitIdle before probe teardown returned "
                          << static_cast<int>(idle_result) << '\n';
                success = false;
            }
        }
        presenter.clearDiagnosticPipeline();
        scene_probe.shutdown();
        presenter.shutdown();
        scene_targets.shutdown();
        scene_descriptors.shutdown();
        lut_textures.shutdown();
        vulkan.shutdown();
        platform.shutdown();

        const std::uint64_t validation_errors = vulkan.validationErrorCount();
        const std::uint64_t validation_warnings = vulkan.validationWarningCount();
        std::cout << "Vulkan validation errors: " << validation_errors << '\n';
        std::cout << "Vulkan validation warnings: " << validation_warnings << '\n';
        if (validation_errors != 0 || validation_warnings != 0) success = false;
        if (success) {
            std::cout << "Vulkan Scene Render LUT sampling probe: passed.\n";
            return 0;
        }
        return 1;
    };

    XlibPlatform::Config platform_config;
    platform_config.output_name = options.output_name;
    platform_config.window_title =
        "GARGANTUA-Delta9 Vulkan Scene Render LUT sampling probe";
    std::string error;
    if (!platform.initialize(platform_config, error)) {
        std::cerr << "[FAIL] XlibPlatform::initialize: " << error << '\n';
        return cleanup(false);
    }

    VulkanContext::Config vulkan_config;
    vulkan_config.enable_validation = true;
    if (!vulkan.initialize(platform.display(), platform.window(), vulkan_config, error)) {
        std::cerr << "[FAIL] VulkanContext::initialize: " << error << '\n';
        return cleanup(false);
    }

    DeflectionLutData deflection_lut;
    deflection_lut.version = 1;
    deflection_lut.count = 16;
    deflection_lut.mass = 0.45;
    deflection_lut.observer_radius = 24.0;
    deflection_lut.b_critical = 3.0 * 1.7320508075688772 * 0.45;
    deflection_lut.b_max = 24.4;
    deflection_lut.epsilon = 1.0e-4;
    deflection_lut.b_split = 6.75;
    deflection_lut.low_fraction = 0.55;
    deflection_lut.samples.resize(deflection_lut.count);
    for (std::uint32_t index = 0; index < deflection_lut.count; ++index) {
        deflection_lut.samples[index] = static_cast<float>(index) * 0.001F;
    }

    DiskMaterialLutData material_lut;
    material_lut.version = 1;
    material_lut.count = 16;
    material_lut.angle_samples = 8;
    material_lut.phase_samples = 4;
    material_lut.seed = 7.3;
    material_lut.color_mix = 0.08;
    material_lut.inner_radius = 2.9;
    material_lut.outer_radius = 10.8;
    material_lut.height_base = 0.10;
    material_lut.height_slope = 0.035;
    material_lut.alpha_scale = 2.2;
    material_lut.max_alpha = 0.95;
    material_lut.entries.resize(material_lut.count);
    for (auto& entry : material_lut.entries) {
        entry = {0.25F, 0.12F, 0.20F, 0.35F};
    }

    if (!lut_textures.initialize(vulkan, deflection_lut, material_lut, error)) {
        std::cerr << "[FAIL] VulkanLutTextures::initialize: " << error << '\n';
        return cleanup(false);
    }
    std::cout << "[OK]   Uploaded both 1D LUT images.\n";

    if (!scene_descriptors.initialize(vulkan, lut_textures, error)) {
        std::cerr << "[FAIL] VulkanSceneDescriptors::initialize: " << error << '\n';
        return cleanup(false);
    }

    SceneRenderUniforms uniforms{};
    uniforms.camera_position_mass = {19.8F, 3.84F, -13.57F, 0.45F};
    uniforms.lens_domain = {
        3.0F * 1.7320508075688772F * 0.45F, 6.75F, 24.4F, 1.0e-4F
    };
    uniforms.lut_domain = {0.55F, 2.9F, 10.8F, 24.0F};
    uniforms.viewport_phase = {1056.0F, 594.0F, 0.0F, 0.9F};
    uniforms.screen_transform = {-0.6F, 0.12F, -0.2443461F, 1.6F};
    for (std::uint32_t slot = 0; slot < VulkanSceneDescriptors::kFramesInFlight; ++slot) {
        if (!scene_descriptors.updateUniforms(slot, uniforms, error)) {
            std::cerr << "[FAIL] VulkanSceneDescriptors::updateUniforms: " << error << '\n';
            return cleanup(false);
        }
    }
    std::cout << "[OK]   Created two frame-slot descriptor sets and updated both UBOs.\n";

    if (!presenter.initialize(vulkan, static_cast<std::uint32_t>(platform.width()),
                              static_cast<std::uint32_t>(platform.height()), error)) {
        std::cerr << "[FAIL] VulkanPresenter::initialize: " << error << '\n';
        return cleanup(false);
    }

    if (!scene_targets.initialize(vulkan, presenter.extent(), error)) {
        std::cerr << "[FAIL] VulkanSceneRenderTargets::initialize: " << error << '\\n';
        return cleanup(false);
    }
    const VkExtent2D scene_extent = scene_targets.extent();
    const VkExtent2D expected_scene_extent =
        VulkanSceneRenderTargets::sceneExtentForOutput(presenter.extent());
    if (scene_extent.width != expected_scene_extent.width ||
        scene_extent.height != expected_scene_extent.height) {
        std::cerr << "[FAIL] Scene Render extent does not match the 55% even-rounded output scale.\\n";
        return cleanup(false);
    }
    std::cout << "[OK]   Created " << VulkanSceneRenderTargets::kFramesInFlight
              << " per-frame HDR targets (RGBA16F) at " << scene_extent.width << 'x'
              << scene_extent.height << " (55% of " << presenter.extent().width << 'x'
              << presenter.extent().height << ").\\n";
    if (!renderSceneTargetsOnce(vulkan, scene_targets, error)) {
        std::cerr << "[FAIL] Executing Scene Render HDR clear passes: " << error << '\\n';
        return cleanup(false);
    }
    std::cout << "[OK]   Executed both HDR Scene Render passes; images finish in "
                 "SHADER_READ_ONLY_OPTIMAL.\\n";

    if (!scene_probe.initialize(vulkan, presenter.renderPass(), scene_descriptors.layout(),
                                options.vertex_spirv, options.fragment_spirv, error)) {
        std::cerr << "[FAIL] VulkanSceneProbePipeline::initialize: " << error << '\n';
        return cleanup(false);
    }

    std::array<VkDescriptorSet, VulkanSceneDescriptors::kFramesInFlight> descriptor_sets{};
    for (std::uint32_t slot = 0; slot < VulkanSceneDescriptors::kFramesInFlight; ++slot) {
        descriptor_sets[slot] = scene_descriptors.descriptorSet(slot);
    }
    if (!presenter.setDiagnosticPipeline(scene_probe.pipeline(),
                                         scene_probe.pipelineLayout(),
                                         descriptor_sets, error)) {
        std::cerr << "[FAIL] VulkanPresenter::setDiagnosticPipeline: " << error << '\n';
        return cleanup(false);
    }

    const auto& properties = vulkan.physicalDeviceProperties();
    std::cout << "Vulkan device: " << properties.deviceName << '\n';
    std::cout << "Swapchain format: " << static_cast<int>(presenter.format()) << '\n';
    std::cout << "[OK]   Bound descriptor sets to diagnostic graphics pipeline.\n";
    std::cout << "[OK]   Fragment shader samples both deflection and disk-material LUTs.\n";
    std::cout << "[INFO] Diagnostic fullscreen shader only; not the production HDR Scene Render pass.\n";
    std::cout << "The selected output will show diagnostic false-color shading for "
              << options.seconds << " second(s).\n";

    const auto stop_at = std::chrono::steady_clock::now() +
                         std::chrono::seconds(options.seconds);
    bool success = true;
    std::uint64_t resize_events = 0;
    while (std::chrono::steady_clock::now() < stop_at &&
           !platform.closeRequested() && success) {
        Event event;
        while (platform.pollEvent(event)) {
            if (event.type == EventType::Resized) {
                const bool extent_changed =
                    event.width <= 0 || event.height <= 0 ||
                    static_cast<std::uint32_t>(event.width) != presenter.extent().width ||
                    static_cast<std::uint32_t>(event.height) != presenter.extent().height;
                if (extent_changed) {
                    ++resize_events;
                    std::cout << "[X11] Window extent changed to " << event.width << 'x'
                              << event.height << '\n';
                    presenter.notifyResize("X11 ConfigureNotify during Scene probe");
                    if (event.width > 0 && event.height > 0 &&
                        !scene_targets.resize(
                            VkExtent2D{static_cast<std::uint32_t>(event.width),
                                       static_cast<std::uint32_t>(event.height)}, error)) {
                        std::cerr << "[FAIL] VulkanSceneRenderTargets::resize: " << error << '\\n';
                        success = false;
                        break;
                    }
                    if (event.width > 0 && event.height > 0 &&
                        !renderSceneTargetsOnce(vulkan, scene_targets, error)) {
                        std::cerr << "[FAIL] Rendering resized HDR Scene Render targets: "
                                  << error << '\\n';
                        success = false;
                        break;
                    }
                } else {
                    std::cout << "[X11] Ignoring no-op ConfigureNotify (extent unchanged: "
                              << event.width << 'x' << event.height << ").\n";
                }
            } else if (event.type == EventType::OutputChanged) {
                std::cout << "[X11] Output geometry changed to " << event.width << 'x'
                          << event.height
                          << "; waiting for the actual window ConfigureNotify.\n";
            } else if (event.type == EventType::OutputUnavailable) {
                std::cerr << "[FAIL] Selected output unavailable: " << platform.lastError() << '\n';
                success = false;
                break;
            } else if (event.type == EventType::CloseRequested) {
                break;
            }
        }
        if (!success) break;

        const int width = platform.width();
        const int height = platform.height();
        const std::uint32_t draw_width = width > 0 ? static_cast<std::uint32_t>(width) : 0U;
        const std::uint32_t draw_height = height > 0 ? static_cast<std::uint32_t>(height) : 0U;
        bool presented = false;
        if (!presenter.drawFrame(draw_width, draw_height, presented, error)) {
            std::cerr << "[FAIL] VulkanPresenter::drawFrame: " << error << '\n';
            success = false;
            break;
        }
        if (!presented || presenter.paused()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    std::cout << "Presented frames: " << presenter.presentedFrameCount() << '\n';
    std::cout << "Swapchain recreations: " << presenter.swapchainRecreationCount() << '\n';
    std::cout << "X11 resize events: " << resize_events << '\n';
    return cleanup(success);
}
