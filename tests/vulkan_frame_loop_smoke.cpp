#include "app/graphics/vulkan/lut_binary.h"
#include "app/graphics/vulkan/vulkan_context.h"
#include "app/graphics/vulkan/vulkan_lut_textures.h"
#include "app/graphics/vulkan/scene_render_ubo.h"
#include "app/graphics/vulkan/vulkan_scene_descriptors.h"
#include "app/graphics/vulkan/vulkan_presenter.h"
#include "app/platform/x11_platform/xlib_platform.h"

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
using gargantua::graphics::VulkanContext;
using gargantua::graphics::VulkanLutTextures;
using gargantua::graphics::SceneRenderUniforms;
using gargantua::graphics::VulkanSceneDescriptors;

static_assert(gargantua::graphics::VulkanPresenter::kFramesInFlight ==
              VulkanSceneDescriptors::kFramesInFlight);
using gargantua::graphics::VulkanPresenter;
using gargantua::platform::Event;
using gargantua::platform::EventType;
using gargantua::platform::XlibPlatform;

struct Options {
    unsigned int seconds = 0;
    std::string output_name;
    bool help = false;
};

void printUsage(const char* executable) {
    std::cout << "Usage: " << executable << " --seconds 1..300 [--output XRANDR_OUTPUT]\n"
                 "Creates an X11 desktop window and continuously presents a dark-purple Vulkan clear.\n"
                 "The test exercises two frame slots and swapchain recreation on X11 resize events.\n"
                 "Use only in an X11 session. The window covers the selected output while running.\n";
}

bool parseOptions(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--help" || argument == "-h") {
            options.help = true;
            return true;
        }
        if (argument == "--seconds") {
            if (++i >= argc) {
                std::cerr << "Missing value for --seconds.\n";
                return false;
            }
            const std::string value = argv[i];
            unsigned int seconds = 0;
            const auto result = std::from_chars(value.data(), value.data() + value.size(), seconds);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
                seconds < 1 || seconds > 300) {
                std::cerr << "--seconds must be an integer from 1 through 300.\n";
                return false;
            }
            options.seconds = seconds;
            continue;
        }
        if (argument == "--output") {
            if (++i >= argc || argv[i][0] == '\0') {
                std::cerr << "Missing value for --output.\n";
                return false;
            }
            options.output_name = argv[i];
            continue;
        }
        std::cerr << "Unknown argument: " << argument << '\n';
        return false;
    }
    if (options.seconds == 0) {
        std::cerr << "An explicit --seconds value is required.\n";
        return false;
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parseOptions(argc, argv, options)) {
        printUsage(argv[0]);
        return 2;
    }
    if (options.help) {
        printUsage(argv[0]);
        return 0;
    }

    XlibPlatform platform;
    XlibPlatform::Config platform_config;
    platform_config.output_name = options.output_name;
    platform_config.window_title = "GARGANTUA-Delta9 Vulkan continuous frame-loop smoke test (purple)";
    std::string error;
    if (!platform.initialize(platform_config, error)) {
        std::cerr << "[FAIL] XlibPlatform::initialize: " << error << '\n';
        return 1;
    }

    VulkanContext vulkan;
    VulkanContext::Config vulkan_config;
    vulkan_config.enable_validation = true;
    if (!vulkan.initialize(platform.display(), platform.window(), vulkan_config, error)) {
        std::cerr << "[FAIL] VulkanContext::initialize: " << error << '\n';
        vulkan.shutdown();
        platform.shutdown();
        return 1;
    }

    // Exercise immutable 1D image creation, staging uploads and shader-read
    // transitions before starting the clear-only presenter frame loop.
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

    VulkanLutTextures lut_textures;
    if (!lut_textures.initialize(vulkan, deflection_lut, material_lut, error)) {
        std::cerr << "[FAIL] VulkanLutTextures::initialize: " << error << '\n';
        lut_textures.shutdown();
        vulkan.shutdown();
        platform.shutdown();
        return 1;
    }
    std::cout << "[OK]   Uploaded 1D LUT images: R32_SFLOAT "
              << lut_textures.deflectionCount() << " texels, R32G32B32A32_SFLOAT "
              << lut_textures.materialCount() << " texels.\n";

    VulkanSceneDescriptors scene_descriptors;
    if (!scene_descriptors.initialize(vulkan, lut_textures, error)) {
        std::cerr << "[FAIL] VulkanSceneDescriptors::initialize: " << error << '\n';
        scene_descriptors.shutdown();
        lut_textures.shutdown();
        vulkan.shutdown();
        platform.shutdown();
        return 1;
    }

    SceneRenderUniforms scene_uniforms{};
    scene_uniforms.camera_position_mass = {19.8F, 3.84F, -13.57F, 0.45F};
    scene_uniforms.lens_domain = {
        3.0F * 1.7320508075688772F * 0.45F,
        6.75F,
        24.4F,
        1.0e-4F
    };
    scene_uniforms.lut_domain = {0.55F, 2.9F, 10.8F, 24.0F};
    scene_uniforms.viewport_phase = {1056.0F, 594.0F, 0.0F, 0.9F};
    scene_uniforms.screen_transform = {-0.6F, 0.12F, -0.2443461F, 1.6F};

    for (std::uint32_t slot = 0; slot < VulkanSceneDescriptors::kFramesInFlight; ++slot) {
        if (!scene_descriptors.updateUniforms(slot, scene_uniforms, error)) {
            std::cerr << "[FAIL] VulkanSceneDescriptors::updateUniforms: " << error << '\n';
            scene_descriptors.shutdown();
            lut_textures.shutdown();
            vulkan.shutdown();
            platform.shutdown();
            return 1;
        }
    }
    std::cout << "[OK]   Scene Render descriptor sets created and UBOs updated for "
              << VulkanSceneDescriptors::kFramesInFlight
              << " frame slots (binding 0 UBO; bindings 1/2 LUT samplers).\n";
    std::cout << "[INFO] Descriptor sets are prepared but not yet bound to a graphics pipeline.\n";

    VulkanPresenter presenter;
    if (!presenter.initialize(vulkan, static_cast<std::uint32_t>(platform.width()),
                              static_cast<std::uint32_t>(platform.height()), error)) {
        std::cerr << "[FAIL] VulkanPresenter::initialize: " << error << '\n';
        presenter.shutdown();
        scene_descriptors.shutdown();
        lut_textures.shutdown();
        vulkan.shutdown();
        platform.shutdown();
        return 1;
    }

    const auto& properties = vulkan.physicalDeviceProperties();
    std::cout << "X11 display: " << DisplayString(platform.display()) << '\n';
    std::cout << "Selected output: " << platform.output().name << " at "
              << platform.output().x << ',' << platform.output().y << ' '
              << platform.output().width << 'x' << platform.output().height << '\n';
    std::cout << "Vulkan device: " << properties.deviceName << '\n';
    std::cout << "Device API version: " << VK_VERSION_MAJOR(properties.apiVersion) << '.'
              << VK_VERSION_MINOR(properties.apiVersion) << '.'
              << VK_VERSION_PATCH(properties.apiVersion) << '\n';
    std::cout << "Frames in flight: " << VulkanPresenter::kFramesInFlight << '\n';
    std::cout << "Present wait semaphores: one per swapchain image\n";
    std::cout << "Present fences: "
              << (vulkan.swapchainMaintenance1Enabled()
                      ? "VK_EXT_swapchain_maintenance1 enabled"
                      : "unavailable; image reacquire fallback")
              << '\n';
    if (vulkan.validationEnabled()) {
        std::cout << "[OK]   VK_LAYER_KHRONOS_validation enabled\n";
    } else {
        std::cout << "[INFO] VK_LAYER_KHRONOS_validation unavailable or disabled\n";
    }

    std::cout << "Continuously presenting for " << options.seconds
              << " second(s); expected color is dark purple.\n";

    const auto stop_at = std::chrono::steady_clock::now() + std::chrono::seconds(options.seconds);
    bool output_unavailable = false;
    bool failed = false;
    std::uint64_t resize_events = 0;
    std::uint64_t output_geometry_events = 0;

    while (std::chrono::steady_clock::now() < stop_at && !platform.closeRequested()) {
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
                    presenter.notifyResize("X11 ConfigureNotify");
                } else {
                    std::cout << "[X11] Ignoring no-op ConfigureNotify (extent unchanged: "
                              << event.width << 'x' << event.height << ").\n";
                }
            } else if (event.type == EventType::OutputChanged) {
                ++output_geometry_events;
                std::cout << "[X11] Output geometry changed to " << event.width << 'x'
                          << event.height
                          << "; waiting for the actual window ConfigureNotify.\n";
            } else if (event.type == EventType::OutputUnavailable) {
                output_unavailable = true;
                std::cerr << "[FAIL] Selected output unavailable: " << platform.lastError() << '\n';
                break;
            } else if (event.type == EventType::CloseRequested) {
                break;
            }
        }
        if (output_unavailable || platform.closeRequested()) break;

        bool presented = false;
        if (!presenter.drawFrame(static_cast<std::uint32_t>(platform.width()),
                                 static_cast<std::uint32_t>(platform.height()),
                                 presented, error)) {
            std::cerr << "[FAIL] VulkanPresenter::drawFrame: " << error << '\n';
            failed = true;
            break;
        }
        if (!presented || presenter.paused()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    std::cout << "Presented frames: " << presenter.presentedFrameCount() << '\n';
    std::cout << "Swapchain recreations: " << presenter.swapchainRecreationCount() << '\n';
    std::cout << "X11 window resize events: " << resize_events << '\n';
    std::cout << "XRandR output geometry events: " << output_geometry_events << '\n';
    std::cout << "Final swapchain extent: " << presenter.extent().width << 'x'
              << presenter.extent().height << '\n';

    presenter.shutdown();
    scene_descriptors.shutdown();
    lut_textures.shutdown();
    vulkan.shutdown();
    platform.shutdown();

    const std::uint64_t validation_errors = vulkan.validationErrorCount();
    const std::uint64_t validation_warnings = vulkan.validationWarningCount();
    std::cout << "Vulkan validation errors: " << validation_errors << '\n';
    std::cout << "Vulkan validation warnings: " << validation_warnings << '\n';

    if (output_unavailable || failed || validation_errors != 0) return 1;
    std::cout << "Vulkan continuous frame-loop smoke test: passed.\n";
    return 0;
}
