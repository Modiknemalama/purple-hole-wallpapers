#include "app/graphics/vulkan/vulkan_context.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace gargantua::graphics {
namespace {

template <typename T>
bool hasName(const std::vector<T>& values, const char* name) {
    return std::any_of(values.begin(), values.end(), [name](const T& value) {
        return std::strcmp(value.extensionName, name) == 0;
    });
}

bool hasLayer(const std::vector<VkLayerProperties>& values, const char* name) {
    return std::any_of(values.begin(), values.end(), [name](const VkLayerProperties& value) {
        return std::strcmp(value.layerName, name) == 0;
    });
}

int deviceTypeScore(VkPhysicalDeviceType type) {
    switch (type) {
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 500;
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 400;
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return 300;
        case VK_PHYSICAL_DEVICE_TYPE_CPU: return 100;
        default: return 0;
    }
}

std::string resultDescription(const char* operation, VkResult result) {
    return std::string(operation) + " failed with VkResult " + std::to_string(static_cast<int>(result)) + ".";
}

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                             VkDebugUtilsMessageTypeFlagsEXT,
                                             const VkDebugUtilsMessengerCallbackDataEXT* callback_data,
                                             void* user_data) {
    const char* level = (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0
                            ? "ERROR"
                            : "WARNING";
    const char* message = callback_data && callback_data->pMessage ? callback_data->pMessage
                                                                    : "No validation message text.";
    if (user_data != nullptr) {
        static_cast<VulkanContext*>(user_data)->recordValidationMessage(severity);
    }
    std::cerr << "[Vulkan][" << level << "] " << message << '\n';
    return VK_FALSE;
}

struct DeviceCandidate {
    VkPhysicalDevice handle = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties properties{};
    std::uint32_t graphics_queue_family = UINT32_MAX;
    std::uint32_t present_queue_family = UINT32_MAX;
    std::uint32_t graphics_timestamp_valid_bits = 0;
    VkSurfaceCapabilitiesKHR surface_capabilities{};
    std::vector<VkSurfaceFormatKHR> surface_formats;
    std::vector<VkPresentModeKHR> present_modes;
    bool supports_swapchain_maintenance1 = false;
    int score = std::numeric_limits<int>::min();
};

bool inspectCandidate(VkPhysicalDevice physical_device, VkSurfaceKHR surface,
                      bool allow_swapchain_maintenance1, DeviceCandidate& candidate) {
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physical_device, &properties);
    if (properties.apiVersion < VK_API_VERSION_1_2) return false;

    std::uint32_t extension_count = 0;
    if (vkEnumerateDeviceExtensionProperties(physical_device, nullptr, &extension_count, nullptr) != VK_SUCCESS)
        return false;
    std::vector<VkExtensionProperties> extensions(extension_count);
    if (extension_count > 0 &&
        vkEnumerateDeviceExtensionProperties(physical_device, nullptr, &extension_count, extensions.data()) !=
            VK_SUCCESS)
        return false;
    if (!hasName(extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) return false;

    if (allow_swapchain_maintenance1 &&
        hasName(extensions, VK_EXT_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME)) {
        VkPhysicalDeviceSwapchainMaintenance1FeaturesEXT maintenance_features{};
        maintenance_features.sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_EXT;

        VkPhysicalDeviceFeatures2 features{};
        features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        features.pNext = &maintenance_features;
        vkGetPhysicalDeviceFeatures2(physical_device, &features);
        candidate.supports_swapchain_maintenance1 =
            maintenance_features.swapchainMaintenance1 == VK_TRUE;
    }

    std::uint32_t family_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &family_count, nullptr);
    if (family_count == 0) return false;

    std::vector<VkQueueFamilyProperties> families(family_count);
    vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &family_count, families.data());

    const std::uint32_t invalid_family = UINT32_MAX;
    std::uint32_t first_graphics = invalid_family;
    std::uint32_t first_present = invalid_family;
    std::uint32_t unified_family = invalid_family;

    for (std::uint32_t i = 0; i < family_count; ++i) {
        if (families[i].queueCount == 0) continue;

        const bool supports_graphics = (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0;
        if (supports_graphics && first_graphics == invalid_family) first_graphics = i;

        VkBool32 supports_present = VK_FALSE;
        const VkResult present_result =
            vkGetPhysicalDeviceSurfaceSupportKHR(physical_device, i, surface, &supports_present);
        if (present_result != VK_SUCCESS) continue;

        if (supports_present && first_present == invalid_family) first_present = i;
        if (supports_graphics && supports_present) {
            unified_family = i;
            break;
        }
    }

    if (unified_family != invalid_family) {
        candidate.graphics_queue_family = unified_family;
        candidate.present_queue_family = unified_family;
    } else if (first_graphics != invalid_family && first_present != invalid_family) {
        candidate.graphics_queue_family = first_graphics;
        candidate.present_queue_family = first_present;
    } else {
        return false;
    }
    candidate.graphics_timestamp_valid_bits =
        families[candidate.graphics_queue_family].timestampValidBits;

    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical_device, surface,
                                                   &candidate.surface_capabilities) != VK_SUCCESS)
        return false;

    std::uint32_t format_count = 0;
    if (vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count, nullptr) != VK_SUCCESS ||
        format_count == 0)
        return false;
    candidate.surface_formats.resize(format_count);
    if (vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count,
                                             candidate.surface_formats.data()) != VK_SUCCESS ||
        format_count == 0)
        return false;
    candidate.surface_formats.resize(format_count);

    std::uint32_t present_mode_count = 0;
    if (vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_mode_count, nullptr) !=
            VK_SUCCESS ||
        present_mode_count == 0)
        return false;
    candidate.present_modes.resize(present_mode_count);
    if (vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_mode_count,
                                                  candidate.present_modes.data()) != VK_SUCCESS ||
        present_mode_count == 0)
        return false;
    candidate.present_modes.resize(present_mode_count);

    candidate.handle = physical_device;
    candidate.properties = properties;
    candidate.score = deviceTypeScore(properties.deviceType);
    if (candidate.graphics_queue_family == candidate.present_queue_family) candidate.score += 100;
    return true;
}

}  // namespace

VulkanContext::~VulkanContext() {
    shutdown();
}

bool VulkanContext::initialize(Display* display, Window window, const Config& config, std::string& error) {
    error.clear();
    if (instance_ != VK_NULL_HANDLE || surface_ != VK_NULL_HANDLE || device_ != VK_NULL_HANDLE) {
        error = "VulkanContext is already initialized.";
        return false;
    }
    if (!display || window == 0) {
        error = "VulkanContext requires a valid borrowed Xlib Display and Window.";
        return false;
    }

    display_ = display;
    window_ = window;
    validation_error_count_.store(0, std::memory_order_relaxed);
    validation_warning_count_.store(0, std::memory_order_relaxed);

    if (!createInstance(config.enable_validation, error) || !createSurface(error) ||
        !selectPhysicalDevice(error) || !createLogicalDevice(error)) {
        shutdown();
        return false;
    }
    return true;
}

bool VulkanContext::createInstance(bool enable_validation, std::string& error) {
    const auto enumerate_version = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
        vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion"));
    if (!enumerate_version) {
        error = "The Vulkan loader does not expose vkEnumerateInstanceVersion; Vulkan 1.2 cannot be verified.";
        return false;
    }

    std::uint32_t loader_version = VK_API_VERSION_1_0;
    VkResult result = enumerate_version(&loader_version);
    if (result != VK_SUCCESS) {
        error = resultDescription("vkEnumerateInstanceVersion", result);
        return false;
    }
    if (loader_version < VK_API_VERSION_1_2) {
        error = "The Vulkan loader is older than Vulkan 1.2.";
        return false;
    }

    std::uint32_t extension_count = 0;
    result = vkEnumerateInstanceExtensionProperties(nullptr, &extension_count, nullptr);
    if (result != VK_SUCCESS) {
        error = resultDescription("vkEnumerateInstanceExtensionProperties", result);
        return false;
    }
    std::vector<VkExtensionProperties> available_extensions(extension_count);
    if (extension_count > 0) {
        result = vkEnumerateInstanceExtensionProperties(nullptr, &extension_count, available_extensions.data());
        if (result != VK_SUCCESS) {
            error = resultDescription("vkEnumerateInstanceExtensionProperties", result);
            return false;
        }
        available_extensions.resize(extension_count);
    }

    if (!hasName(available_extensions, VK_KHR_SURFACE_EXTENSION_NAME) ||
        !hasName(available_extensions, VK_KHR_XLIB_SURFACE_EXTENSION_NAME)) {
        error = "The Vulkan loader does not expose VK_KHR_surface and VK_KHR_xlib_surface.";
        return false;
    }

    std::uint32_t layer_count = 0;
    result = vkEnumerateInstanceLayerProperties(&layer_count, nullptr);
    if (result != VK_SUCCESS) {
        error = resultDescription("vkEnumerateInstanceLayerProperties", result);
        return false;
    }
    std::vector<VkLayerProperties> available_layers(layer_count);
    if (layer_count > 0) {
        result = vkEnumerateInstanceLayerProperties(&layer_count, available_layers.data());
        if (result != VK_SUCCESS) {
            error = resultDescription("vkEnumerateInstanceLayerProperties", result);
            return false;
        }
        available_layers.resize(layer_count);
    }

    const bool validation_layer_available = hasLayer(available_layers, "VK_LAYER_KHRONOS_validation");
    const bool debug_utils_available = hasName(available_extensions, VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    const bool get_surface_capabilities2_available =
        hasName(available_extensions, VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME);
    const bool surface_maintenance1_available =
        hasName(available_extensions, VK_EXT_SURFACE_MAINTENANCE_1_EXTENSION_NAME);

    validation_enabled_ = enable_validation && validation_layer_available;
    debug_utils_enabled_ = enable_validation && debug_utils_available;
    surface_maintenance1_enabled_ =
        surface_maintenance1_available && get_surface_capabilities2_available;

    if (enable_validation && !validation_layer_available) {
        std::cerr << "[Vulkan][INFO] VK_LAYER_KHRONOS_validation is not installed; continuing without it.\n";
    }
    if (enable_validation && !debug_utils_available) {
        std::cerr << "[Vulkan][INFO] VK_EXT_debug_utils is unavailable; debug messenger disabled.\n";
    }

    std::vector<const char*> enabled_extensions{
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_XLIB_SURFACE_EXTENSION_NAME,
    };
    if (debug_utils_enabled_) enabled_extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    if (surface_maintenance1_enabled_) {
        // VK_EXT_surface_maintenance1 depends on VK_KHR_get_surface_capabilities2.
        enabled_extensions.push_back(VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME);
        enabled_extensions.push_back(VK_EXT_SURFACE_MAINTENANCE_1_EXTENSION_NAME);
    }

    std::vector<const char*> enabled_layers;
    if (validation_enabled_) enabled_layers.push_back("VK_LAYER_KHRONOS_validation");

    VkApplicationInfo application_info{};
    application_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application_info.pApplicationName = "Purple Hole Wallpapers";
    application_info.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    application_info.pEngineName = "GARGANTUA-Delta9";
    application_info.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    application_info.apiVersion = VK_API_VERSION_1_2;

    VkDebugUtilsMessengerCreateInfoEXT debug_info{};
    debug_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    debug_info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                 VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debug_info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                             VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                             VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debug_info.pfnUserCallback = debugCallback;
    debug_info.pUserData = this;

    VkInstanceCreateInfo create_info{};
    create_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create_info.pNext = debug_utils_enabled_ ? &debug_info : nullptr;
    create_info.pApplicationInfo = &application_info;
    create_info.enabledExtensionCount = static_cast<std::uint32_t>(enabled_extensions.size());
    create_info.ppEnabledExtensionNames = enabled_extensions.data();
    create_info.enabledLayerCount = static_cast<std::uint32_t>(enabled_layers.size());
    create_info.ppEnabledLayerNames = enabled_layers.empty() ? nullptr : enabled_layers.data();

    result = vkCreateInstance(&create_info, nullptr, &instance_);
    if (result != VK_SUCCESS) {
        error = resultDescription("vkCreateInstance", result);
        return false;
    }

    if (debug_utils_enabled_) {
        const auto create_messenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance_, "vkCreateDebugUtilsMessengerEXT"));
        if (create_messenger) {
            result = create_messenger(instance_, &debug_info, nullptr, &debug_messenger_);
            if (result != VK_SUCCESS) {
                std::cerr << "[Vulkan][INFO] Debug messenger creation failed with VkResult "
                          << static_cast<int>(result) << ".\n";
                debug_messenger_ = VK_NULL_HANDLE;
            }
        } else {
            std::cerr << "[Vulkan][INFO] vkCreateDebugUtilsMessengerEXT is unavailable.\n";
            debug_messenger_ = VK_NULL_HANDLE;
        }
    }
    return true;
}

bool VulkanContext::createSurface(std::string& error) {
    VkXlibSurfaceCreateInfoKHR create_info{};
    create_info.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
    create_info.dpy = display_;
    create_info.window = window_;

    const VkResult result = vkCreateXlibSurfaceKHR(instance_, &create_info, nullptr, &surface_);
    if (result != VK_SUCCESS) {
        error = resultDescription("vkCreateXlibSurfaceKHR", result);
        return false;
    }
    return true;
}

bool VulkanContext::selectPhysicalDevice(std::string& error) {
    std::uint32_t device_count = 0;
    VkResult result = vkEnumeratePhysicalDevices(instance_, &device_count, nullptr);
    if (result != VK_SUCCESS) {
        error = resultDescription("vkEnumeratePhysicalDevices", result);
        return false;
    }
    if (device_count == 0) {
        error = "The Vulkan instance found no physical devices.";
        return false;
    }

    std::vector<VkPhysicalDevice> devices(device_count);
    result = vkEnumeratePhysicalDevices(instance_, &device_count, devices.data());
    if (result != VK_SUCCESS) {
        error = resultDescription("vkEnumeratePhysicalDevices", result);
        return false;
    }
    devices.resize(device_count);

    DeviceCandidate best;
    for (VkPhysicalDevice device : devices) {
        DeviceCandidate candidate;
        if (inspectCandidate(device, surface_, surface_maintenance1_enabled_, candidate) &&
            candidate.score > best.score) {
            best = std::move(candidate);
        }
    }

    if (best.handle == VK_NULL_HANDLE) {
        error = "No Vulkan 1.2 device supports VK_KHR_swapchain and compatible graphics/present queues for this Xlib surface.";
        return false;
    }

    physical_device_ = best.handle;
    properties_ = best.properties;
    graphics_queue_family_ = best.graphics_queue_family;
    present_queue_family_ = best.present_queue_family;
    graphics_timestamp_valid_bits_ = best.graphics_timestamp_valid_bits;
    surface_capabilities_ = best.surface_capabilities;
    surface_formats_ = std::move(best.surface_formats);
    present_modes_ = std::move(best.present_modes);
    swapchain_maintenance1_supported_ = best.supports_swapchain_maintenance1;
    return true;
}

bool VulkanContext::createLogicalDevice(std::string& error) {
    const float queue_priority = 1.0f;
    std::vector<VkDeviceQueueCreateInfo> queue_create_infos;

    VkDeviceQueueCreateInfo graphics_queue_info{};
    graphics_queue_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    graphics_queue_info.queueFamilyIndex = graphics_queue_family_;
    graphics_queue_info.queueCount = 1;
    graphics_queue_info.pQueuePriorities = &queue_priority;
    queue_create_infos.push_back(graphics_queue_info);

    if (present_queue_family_ != graphics_queue_family_) {
        VkDeviceQueueCreateInfo present_queue_info{};
        present_queue_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        present_queue_info.queueFamilyIndex = present_queue_family_;
        present_queue_info.queueCount = 1;
        present_queue_info.pQueuePriorities = &queue_priority;
        queue_create_infos.push_back(present_queue_info);
    }

    std::vector<const char*> device_extensions{VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkPhysicalDeviceSwapchainMaintenance1FeaturesEXT maintenance_features{};
    if (swapchain_maintenance1_supported_) {
        maintenance_features.sType =
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_EXT;
        maintenance_features.swapchainMaintenance1 = VK_TRUE;
        device_extensions.push_back(VK_EXT_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME);
    }
    VkPhysicalDeviceFeatures enabled_features{};

    VkDeviceCreateInfo create_info{};
    create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    create_info.pNext = swapchain_maintenance1_supported_ ? &maintenance_features : nullptr;
    create_info.queueCreateInfoCount = static_cast<std::uint32_t>(queue_create_infos.size());
    create_info.pQueueCreateInfos = queue_create_infos.data();
    create_info.enabledExtensionCount = static_cast<std::uint32_t>(device_extensions.size());
    create_info.ppEnabledExtensionNames = device_extensions.data();
    create_info.pEnabledFeatures = &enabled_features;

    const VkResult result = vkCreateDevice(physical_device_, &create_info, nullptr, &device_);
    if (result != VK_SUCCESS) {
        error = resultDescription("vkCreateDevice", result);
        return false;
    }

    vkGetDeviceQueue(device_, graphics_queue_family_, 0, &graphics_queue_);
    vkGetDeviceQueue(device_, present_queue_family_, 0, &present_queue_);
    if (graphics_queue_ == VK_NULL_HANDLE || present_queue_ == VK_NULL_HANDLE) {
        error = "vkGetDeviceQueue returned a null graphics or present queue.";
        return false;
    }
    swapchain_maintenance1_enabled_ = swapchain_maintenance1_supported_;
    if (swapchain_maintenance1_enabled_) {
        std::cout << "[Vulkan][INFO] VK_EXT_swapchain_maintenance1 present fences enabled.\n";
    } else {
        std::cout << "[Vulkan][INFO] VK_EXT_swapchain_maintenance1 unavailable; using image reacquire synchronization.\n";
    }
    return true;
}

void VulkanContext::recordValidationMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity) noexcept {
    if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
        validation_error_count_.fetch_add(1, std::memory_order_relaxed);
    } else if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
        validation_warning_count_.fetch_add(1, std::memory_order_relaxed);
    }
}

void VulkanContext::shutdown() noexcept {
    if (device_ != VK_NULL_HANDLE) {
        (void)vkDeviceWaitIdle(device_);
        vkDestroyDevice(device_, nullptr);
        device_ = VK_NULL_HANDLE;
    }
    graphics_queue_ = VK_NULL_HANDLE;
    present_queue_ = VK_NULL_HANDLE;
    graphics_timestamp_valid_bits_ = 0;

    if (surface_ != VK_NULL_HANDLE && instance_ != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance_, surface_, nullptr);
        surface_ = VK_NULL_HANDLE;
    }

    if (debug_messenger_ != VK_NULL_HANDLE && instance_ != VK_NULL_HANDLE) {
        const auto destroy_messenger = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance_, "vkDestroyDebugUtilsMessengerEXT"));
        if (destroy_messenger) destroy_messenger(instance_, debug_messenger_, nullptr);
        debug_messenger_ = VK_NULL_HANDLE;
    }

    if (instance_ != VK_NULL_HANDLE) {
        vkDestroyInstance(instance_, nullptr);
        instance_ = VK_NULL_HANDLE;
    }

    physical_device_ = VK_NULL_HANDLE;
    display_ = nullptr;
    window_ = 0;
    graphics_queue_family_ = UINT32_MAX;
    present_queue_family_ = UINT32_MAX;
    properties_ = {};
    surface_capabilities_ = {};
    surface_formats_.clear();
    present_modes_.clear();
    validation_enabled_ = false;
    debug_utils_enabled_ = false;
    surface_maintenance1_enabled_ = false;
    swapchain_maintenance1_supported_ = false;
    swapchain_maintenance1_enabled_ = false;
}

}  // namespace gargantua::graphics
