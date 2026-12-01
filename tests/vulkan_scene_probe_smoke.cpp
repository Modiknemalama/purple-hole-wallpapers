#include "app/graphics/vulkan/lut_binary.h"
#include "app/graphics/vulkan/scene_render_ubo.h"
#include "app/graphics/vulkan/vulkan_context.h"
#include "app/graphics/vulkan/vulkan_lut_textures.h"
#include "app/graphics/vulkan/vulkan_scene_descriptors.h"
#include "app/graphics/vulkan/vulkan_scene_probe_pipeline.h"
#include "app/graphics/vulkan/vulkan_post_descriptors.h"
#include "app/graphics/vulkan/vulkan_scene_render_targets.h"
#include "app/graphics/vulkan/vulkan_presenter.h"
#include "app/platform/x11_platform/xlib_platform.h"

#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace {

using gargantua::graphics::DeflectionLutData;
using gargantua::graphics::DiskMaterialLutData;
using gargantua::graphics::SceneRenderUniforms;
using gargantua::graphics::VulkanContext;
using gargantua::graphics::VulkanLutTextures;
using gargantua::graphics::VulkanPresenter;
using gargantua::graphics::VulkanSceneDescriptors;
using gargantua::graphics::VulkanSceneProbePipeline;
using gargantua::graphics::VulkanPostDescriptors;
using gargantua::graphics::VulkanSceneRenderTargets;

static_assert(VulkanPresenter::kFramesInFlight ==
              VulkanSceneRenderTargets::kFramesInFlight);
using gargantua::platform::Event;
using gargantua::platform::EventType;
using gargantua::platform::XlibPlatform;

struct Options {
    std::uint32_t seconds = 0;
    std::string output_name;
    std::string vertex_spirv;
    std::string fragment_spirv;
    std::string post_fragment_spirv;
    std::string deflection_lut_path;
    std::string material_lut_path;
    std::string timings_csv_path;
    std::uint32_t scene_scale_percent = 55;
    std::uint32_t warmup_frames = 120;
    double disk_height_base = 0.10;
    double disk_height_slope = 0.035;
};

bool parseOptions(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--seconds" || argument == "--output" ||
            argument == "--vert-spv" || argument == "--frag-spv" ||
            argument == "--post-frag-spv" || argument == "--scene-scale" ||
            argument == "--warmup-frames" || argument == "--deflection-lut" ||
            argument == "--material-lut" || argument == "--timings-csv" ||
            argument == "--disk-height-base" || argument == "--disk-height-slope") {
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
            } else if (argument == "--frag-spv") {
                options.fragment_spirv = value;
            } else if (argument == "--post-frag-spv") {
                options.post_fragment_spirv = value;
            } else if (argument == "--scene-scale" || argument == "--warmup-frames") {
                std::uint32_t parsed_value = 0;
                const auto parsed =
                    std::from_chars(value.data(), value.data() + value.size(), parsed_value);
                if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) {
                    std::cerr << argument << " must be an unsigned integer.\n";
                    return false;
                }
                if (argument == "--scene-scale") {
                    if (parsed_value < 1U || parsed_value > 100U) {
                        std::cerr << "--scene-scale must be from 1 through 100.\n";
                        return false;
                    }
                    options.scene_scale_percent = parsed_value;
                } else {
                    options.warmup_frames = parsed_value;
                }
            } else if (argument == "--deflection-lut") {
                options.deflection_lut_path = value;
            } else if (argument == "--material-lut") {
                options.material_lut_path = value;
            } else if (argument == "--timings-csv") {
                options.timings_csv_path = value;
            } else if (argument == "--disk-height-base" ||
                       argument == "--disk-height-slope") {
                double parsed_value = 0.0;
                const auto parsed = std::from_chars(
                    value.data(), value.data() + value.size(), parsed_value,
                    std::chars_format::general
                );
                if (parsed.ec != std::errc{} ||
                    parsed.ptr != value.data() + value.size() ||
                    !std::isfinite(parsed_value)) {
                    std::cerr << argument << " must be a finite number.\n";
                    return false;
                }
                if (argument == "--disk-height-base") {
                    if (parsed_value <= 0.0) {
                        std::cerr << "--disk-height-base must be positive.\n";
                        return false;
                    }
                    options.disk_height_base = parsed_value;
                } else {
                    if (parsed_value < 0.0) {
                        std::cerr << "--disk-height-slope must be nonnegative.\n";
                        return false;
                    }
                    options.disk_height_slope = parsed_value;
                }
            }
            continue;
        }
        std::cerr << "Unknown argument: " << argument << '\n';
        return false;
    }

    if (options.deflection_lut_path.empty() != options.material_lut_path.empty()) {
        std::cerr << "Pass both --deflection-lut and --material-lut, or neither.\n";
        return false;
    }
    if (options.seconds == 0 || options.vertex_spirv.empty() ||
        options.fragment_spirv.empty() || options.post_fragment_spirv.empty()) {
        std::cerr << "Usage: " << argv[0]
                  << " --seconds 1..300 [--output XRANDR_OUTPUT]"
                     " --vert-spv VERT_SPV --frag-spv SCENE_FRAG_SPV"
                     " --post-frag-spv POST_FRAG_SPV [--scene-scale 1..100]"
                     " [--warmup-frames N] [--deflection-lut FILE --material-lut FILE]"
                     " [--disk-height-base VALUE --disk-height-slope VALUE]"
                     " [--timings-csv FILE]\n";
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
    VulkanPostDescriptors post_descriptors;
    VulkanSceneProbePipeline scene_probe;
    VulkanSceneProbePipeline post_probe;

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
        post_probe.shutdown();
        scene_probe.shutdown();
        presenter.shutdown();
        post_descriptors.shutdown();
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
            std::cout << "Vulkan Scene Render + Post two-pass probe: passed.\n";
            return 0;
        }
        return 1;
    };

    XlibPlatform::Config platform_config;
    platform_config.output_name = options.output_name;
    platform_config.window_title =
        "GARGANTUA-Delta9 Vulkan Scene Render + Post two-pass probe";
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
    DiskMaterialLutData material_lut;
    if (!options.deflection_lut_path.empty()) {
        if (!gargantua::graphics::loadDeflectionLut(
                options.deflection_lut_path, deflection_lut, error) ||
            !gargantua::graphics::loadDiskMaterialLut(
                options.material_lut_path, material_lut, error)) {
            std::cerr << "[FAIL] LUT file loading: " << error << '\n';
            return cleanup(false);
        }
        const auto close_enough = [](double actual, double expected) {
            return std::abs(actual - expected) <=
                   std::max(1.0e-8, std::abs(expected) * 1.0e-6);
        };
        if (!close_enough(deflection_lut.mass, 0.45) ||
            !close_enough(deflection_lut.observer_radius, 24.3090620963) ||
            !close_enough(deflection_lut.b_critical, 3.0 * 1.7320508075688772 * 0.45) ||
            !close_enough(deflection_lut.b_split, 6.75) ||
            !close_enough(deflection_lut.epsilon, 1.0e-4) ||
            !close_enough(deflection_lut.low_fraction, 0.55) ||
            !close_enough(material_lut.seed, 7.3) ||
            !close_enough(material_lut.inner_radius, 2.9) ||
            !close_enough(material_lut.outer_radius, 10.8) ||
            !close_enough(material_lut.height_base, options.disk_height_base) ||
            !close_enough(material_lut.height_slope, options.disk_height_slope) ||
            !close_enough(material_lut.color_mix, 0.08) ||
            !close_enough(material_lut.alpha_scale, 2.2) ||
            !close_enough(material_lut.max_alpha, 0.95)) {
            std::cerr << "[FAIL] LUT metadata does not match the benchmark shader contract.\n";
            return cleanup(false);
        }
        std::cout << "[OK]   Loaded binary LUTs: deflection=" << deflection_lut.count
                  << ", material=" << material_lut.count << " radial entries.\n";
    } else {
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
        material_lut.version = 1;
        material_lut.count = 16;
        material_lut.angle_samples = 8;
        material_lut.phase_samples = 4;
        material_lut.seed = 7.3;
        material_lut.color_mix = 0.08;
        material_lut.inner_radius = 2.9;
        material_lut.outer_radius = 10.8;
        material_lut.height_base = options.disk_height_base;
        material_lut.height_slope = options.disk_height_slope;
        material_lut.alpha_scale = 2.2;
        material_lut.max_alpha = 0.95;
        material_lut.entries.resize(material_lut.count);
        for (auto& entry : material_lut.entries) {
            entry = {0.25F, 0.12F, 0.20F, 0.35F};
        }
        std::cout << "[INFO] Using synthetic 16-entry LUTs (smoke mode).\n";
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


    if (!presenter.initialize(vulkan, static_cast<std::uint32_t>(platform.width()),
                              static_cast<std::uint32_t>(platform.height()), error, true)) {
        std::cerr << "[FAIL] VulkanPresenter::initialize: " << error << '\n';
        return cleanup(false);
    }

    if (!scene_targets.initialize(vulkan, presenter.extent(), error,
                                  options.scene_scale_percent)) {
        std::cerr << "[FAIL] VulkanSceneRenderTargets::initialize: " << error << '\n';
        return cleanup(false);
    }
    if (!post_descriptors.initialize(vulkan, scene_targets, error)) {
        std::cerr << "[FAIL] VulkanPostDescriptors::initialize: " << error << '\n';
        return cleanup(false);
    }
    std::cout << "[OK]   Created two Post descriptor sets for matching HDR frame slots.\n";

    const VkExtent2D scene_extent = scene_targets.extent();
    const VkExtent2D expected_scene_extent =
        VulkanSceneRenderTargets::sceneExtentForOutput(
            presenter.extent(), options.scene_scale_percent);
    if (scene_extent.width != expected_scene_extent.width ||
        scene_extent.height != expected_scene_extent.height) {
        std::cerr << "[FAIL] Scene Render extent does not match the requested even-rounded scale.\n";
        return cleanup(false);
    }
    std::cout << "[OK]   Created " << VulkanSceneRenderTargets::kFramesInFlight
              << " per-frame HDR targets (RGBA16F) at " << scene_extent.width << 'x'
              << scene_extent.height << " (" << options.scene_scale_percent << "% of "
              << presenter.extent().width << 'x' << presenter.extent().height << ").\n";

    SceneRenderUniforms uniforms{};
    uniforms.camera_position_mass = {19.8F, 3.84F, -13.57F,
                                      static_cast<float>(deflection_lut.mass)};
    uniforms.lens_domain = {
        static_cast<float>(deflection_lut.b_critical),
        static_cast<float>(deflection_lut.b_split),
        static_cast<float>(deflection_lut.b_max),
        static_cast<float>(deflection_lut.epsilon)
    };
    uniforms.lut_domain = {
        static_cast<float>(deflection_lut.low_fraction),
        static_cast<float>(material_lut.inner_radius),
        static_cast<float>(material_lut.outer_radius),
        static_cast<float>(deflection_lut.observer_radius)
    };
    uniforms.viewport_phase = {static_cast<float>(scene_extent.width),
                               static_cast<float>(scene_extent.height), 0.0F, 0.9F};
    uniforms.screen_transform = {-0.6F, 0.12F, -0.2443461F, 1.6F};
    for (std::uint32_t slot = 0; slot < VulkanSceneDescriptors::kFramesInFlight; ++slot) {
        if (!scene_descriptors.updateUniforms(slot, uniforms, error)) {
            std::cerr << "[FAIL] VulkanSceneDescriptors::updateUniforms: " << error << '\n';
            return cleanup(false);
        }
    }
    std::cout << "[OK]   Created two frame-slot descriptor sets and updated both UBOs.\n";

    if (!scene_probe.initialize(vulkan, scene_targets.renderPass(),
                                scene_descriptors.layout(),
                                options.vertex_spirv, options.fragment_spirv, error)) {
        std::cerr << "[FAIL] Scene Render diagnostic pipeline: " << error << '\n';
        return cleanup(false);
    }
    if (!post_probe.initialize(vulkan, presenter.renderPass(),
                               post_descriptors.layout(),
                               options.vertex_spirv, options.post_fragment_spirv, error)) {
        std::cerr << "[FAIL] Post diagnostic pipeline: " << error << '\n';
        return cleanup(false);
    }

    std::array<VkDescriptorSet, VulkanSceneDescriptors::kFramesInFlight> scene_sets{};
    std::array<VkDescriptorSet, VulkanPostDescriptors::kFramesInFlight> post_sets{};
    for (std::uint32_t slot = 0; slot < VulkanSceneDescriptors::kFramesInFlight; ++slot) {
        scene_sets[slot] = scene_descriptors.descriptorSet(slot);
        post_sets[slot] = post_descriptors.descriptorSet(slot);
    }
    if (!presenter.setDiagnosticTwoPassPipelines(
            scene_targets, scene_probe.pipeline(), scene_probe.pipelineLayout(),
            scene_sets, post_probe.pipeline(), post_probe.pipelineLayout(),
            post_sets, error)) {
        std::cerr << "[FAIL] VulkanPresenter::setDiagnosticTwoPassPipelines: "
                  << error << '\n';
        return cleanup(false);
    }

    const auto& properties = vulkan.physicalDeviceProperties();
    std::cout << "Vulkan device: " << properties.deviceName << '\n';
    std::cout << "Swapchain format: " << static_cast<int>(presenter.format()) << '\n';
    std::cout << "[OK]   Scene Render shader samples both deflection and disk-material LUTs.\n";
    std::cout << "[OK]   Separate Post shader samples the matching frame-slot RGBA16F image.\n";
    std::cout << "[INFO] Diagnostic two-pass pipeline only; not visual acceptance of the production scene.\n";
    std::cout << "[INFO] GPU timestamps: "
              << (presenter.gpuTimestampsEnabled() ? "enabled" : "unavailable")
              << ", valid bits=" << vulkan.graphicsTimestampValidBits()
              << ", period ns=" << vulkan.physicalDeviceProperties().limits.timestampPeriod
              << ", warm-up frames to discard=" << options.warmup_frames << ".\n";
    std::cout << "The selected output will show tone-mapped diagnostic shading for "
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
                        std::cerr << "[FAIL] VulkanSceneRenderTargets::resize: " << error << '\n';
                        success = false;
                        break;
                    }
                    if (event.width > 0 && event.height > 0 &&
                        !post_descriptors.updateSceneTargets(scene_targets, error)) {
                        std::cerr << "[FAIL] VulkanPostDescriptors::updateSceneTargets: "
                                  << error << '\n';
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

    std::vector<VulkanPresenter::GpuTimestampSample> timing_samples;
    if (!presenter.drainGpuTimestampSamples(timing_samples, error)) {
        std::cerr << "[FAIL] GPU timestamp collection: " << error << '\n';
        success = false;
    }
    if (!options.timings_csv_path.empty()) {
        std::ofstream csv(options.timings_csv_path);
        if (!csv) {
            std::cerr << "[FAIL] Cannot open GPU timing CSV: " << options.timings_csv_path << '\n';
            success = false;
        } else {
            csv << "frame,scene_ms,post_ms\n" << std::setprecision(10);
            for (const auto& sample : timing_samples) {
                csv << sample.frame << ',' << sample.scene_ms << ','
                    << sample.post_ms << '\n';
            }
        }
    }
    std::cout << "Presented frames: " << presenter.presentedFrameCount() << '\n';
    std::cout << "Swapchain recreations: " << presenter.swapchainRecreationCount() << '\n';
    std::cout << "X11 resize events: " << resize_events << '\n';
    std::cout << "GPU timestamp samples: " << timing_samples.size() << '\n';
    return cleanup(success);
}
