#include "app/graphics/vulkan/vulkan_context.h"
#include "app/platform/x11_platform/xlib_platform.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string>
#include <system_error>
#include <thread>

namespace {

using gargantua::graphics::VulkanContext;
using gargantua::platform::Event;
using gargantua::platform::EventType;
using gargantua::platform::XlibPlatform;

struct Options {
    unsigned int seconds = 0;
    std::string output_name;
    bool help = false;
};

void printUsage(const char* executable) {
    std::cout << "Usage: " << executable << " --seconds 1..30 [--output XRANDR_OUTPUT]\n"
                 "Creates a temporary black X11 desktop window, creates a Vulkan Xlib surface,\n"
                 "selects a Vulkan 1.2 device/queues, then closes after the timeout.\n"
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
                seconds < 1 || seconds > 30) {
                std::cerr << "--seconds must be an integer from 1 through 30.\n";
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
    platform_config.window_title = "GARGANTUA-Delta9 Vulkan Xlib smoke test (temporary black window)";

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

    const auto& properties = vulkan.physicalDeviceProperties();
    std::cout << "X11 display: " << DisplayString(platform.display()) << '\n';
    std::cout << "Selected output: " << platform.output().name << " at "
              << platform.output().x << ',' << platform.output().y << ' '
              << platform.output().width << 'x' << platform.output().height << '\n';
    std::cout << "Vulkan device: " << properties.deviceName << '\n';
    std::cout << "Device API version: " << VK_VERSION_MAJOR(properties.apiVersion) << '.'
              << VK_VERSION_MINOR(properties.apiVersion) << '.'
              << VK_VERSION_PATCH(properties.apiVersion) << '\n';
    std::cout << "Graphics queue family: " << vulkan.graphicsQueueFamilyIndex() << '\n';
    std::cout << "Present queue family: " << vulkan.presentQueueFamilyIndex() << '\n';
    std::cout << "VK_KHR_swapchain: enabled\n";
    std::cout << "Surface formats: " << vulkan.surfaceFormats().size() << '\n';
    std::cout << "Present modes: " << vulkan.presentModes().size() << '\n';

    const auto& capabilities = vulkan.surfaceCapabilities();
    if (capabilities.currentExtent.width == UINT32_MAX ||
        capabilities.currentExtent.height == UINT32_MAX) {
        std::cout << "Surface extent: application-selected ("
                  << capabilities.minImageExtent.width << 'x' << capabilities.minImageExtent.height
                  << " .. " << capabilities.maxImageExtent.width << 'x'
                  << capabilities.maxImageExtent.height << ")\n";
    } else {
        std::cout << "Surface current extent: " << capabilities.currentExtent.width << 'x'
                  << capabilities.currentExtent.height << '\n';
    }

    if (vulkan.validationEnabled()) {
        std::cout << "[OK]   VK_LAYER_KHRONOS_validation enabled\n";
    } else {
        std::cout << "[INFO] VK_LAYER_KHRONOS_validation unavailable or disabled\n";
    }
    std::cout << "[OK]   VkInstance, VkSurfaceKHR, VkDevice and compatible queues created\n";

    std::cout << "Temporary desktop window is active for " << options.seconds
              << " second(s). It will close automatically.\n";
    const auto stop_at = std::chrono::steady_clock::now() + std::chrono::seconds(options.seconds);
    bool output_unavailable = false;
    while (std::chrono::steady_clock::now() < stop_at && !platform.closeRequested()) {
        Event event;
        while (platform.pollEvent(event)) {
            if (event.type == EventType::OutputUnavailable) {
                output_unavailable = true;
                std::cerr << "[FAIL] Selected output disappeared: " << platform.lastError() << '\n';
                break;
            }
        }
        if (platform.closeRequested() || output_unavailable) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }

    std::cout << "Vulkan Xlib smoke-test timeout reached; destroying Vulkan before Xlib.\n";
    vulkan.shutdown();
    platform.shutdown();

    if (output_unavailable) return 1;
    std::cout << "Vulkan Xlib surface/device smoke test: passed.\n";
    return 0;
}
