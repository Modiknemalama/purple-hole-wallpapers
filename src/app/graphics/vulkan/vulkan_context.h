#ifndef GARGANTUA_VULKAN_CONTEXT_H
#define GARGANTUA_VULKAN_CONTEXT_H

#ifndef VK_USE_PLATFORM_XLIB_KHR
#define VK_USE_PLATFORM_XLIB_KHR
#endif

#include <X11/Xlib.h>
#include <vulkan/vulkan.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace gargantua::graphics {

// Owns Vulkan objects only. Display* and Window are borrowed from XlibPlatform;
// shut this down before destroying the Xlib window and display.
class VulkanContext {
   public:
    struct Config {
        bool enable_validation = true;
    };

    VulkanContext() = default;
    ~VulkanContext();

    VulkanContext(const VulkanContext&) = delete;
    VulkanContext& operator=(const VulkanContext&) = delete;
    VulkanContext(VulkanContext&&) = delete;
    VulkanContext& operator=(VulkanContext&&) = delete;

    bool initialize(Display* display, Window window, const Config& config, std::string& error);
    void shutdown() noexcept;

    bool initialized() const noexcept {
        return instance_ != VK_NULL_HANDLE && surface_ != VK_NULL_HANDLE && device_ != VK_NULL_HANDLE;
    }
    bool validationEnabled() const noexcept { return validation_enabled_; }
    bool swapchainMaintenance1Enabled() const noexcept { return swapchain_maintenance1_enabled_; }
    std::uint64_t validationErrorCount() const noexcept {
        return validation_error_count_.load(std::memory_order_relaxed);
    }
    std::uint64_t validationWarningCount() const noexcept {
        return validation_warning_count_.load(std::memory_order_relaxed);
    }
    void recordValidationMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity) noexcept;

    VkInstance instance() const noexcept { return instance_; }
    VkSurfaceKHR surface() const noexcept { return surface_; }
    VkPhysicalDevice physicalDevice() const noexcept { return physical_device_; }
    VkDevice device() const noexcept { return device_; }
    VkQueue graphicsQueue() const noexcept { return graphics_queue_; }
    VkQueue presentQueue() const noexcept { return present_queue_; }

    std::uint32_t graphicsQueueFamilyIndex() const noexcept { return graphics_queue_family_; }
    std::uint32_t presentQueueFamilyIndex() const noexcept { return present_queue_family_; }
    std::uint32_t graphicsTimestampValidBits() const noexcept { return graphics_timestamp_valid_bits_; }

    const VkPhysicalDeviceProperties& physicalDeviceProperties() const noexcept { return properties_; }
    const VkSurfaceCapabilitiesKHR& surfaceCapabilities() const noexcept { return surface_capabilities_; }
    const std::vector<VkSurfaceFormatKHR>& surfaceFormats() const noexcept { return surface_formats_; }
    const std::vector<VkPresentModeKHR>& presentModes() const noexcept { return present_modes_; }

   private:
    bool createInstance(bool enable_validation, std::string& error);
    bool createSurface(std::string& error);
    bool selectPhysicalDevice(std::string& error);
    bool createLogicalDevice(std::string& error);

    Display* display_ = nullptr;  // Borrowed; XlibPlatform owns it.
    Window window_ = 0;           // Borrowed; XlibPlatform owns it.

    VkInstance instance_ = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debug_messenger_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice physical_device_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue graphics_queue_ = VK_NULL_HANDLE;
    VkQueue present_queue_ = VK_NULL_HANDLE;

    std::uint32_t graphics_queue_family_ = UINT32_MAX;
    std::uint32_t present_queue_family_ = UINT32_MAX;
    std::uint32_t graphics_timestamp_valid_bits_ = 0;
    VkPhysicalDeviceProperties properties_{};
    VkSurfaceCapabilitiesKHR surface_capabilities_{};
    std::vector<VkSurfaceFormatKHR> surface_formats_;
    std::vector<VkPresentModeKHR> present_modes_;

    bool validation_enabled_ = false;
    bool debug_utils_enabled_ = false;
    bool surface_maintenance1_enabled_ = false;
    bool swapchain_maintenance1_supported_ = false;
    bool swapchain_maintenance1_enabled_ = false;
    std::atomic<std::uint64_t> validation_error_count_{0};
    std::atomic<std::uint64_t> validation_warning_count_{0};
};

}  // namespace gargantua::graphics

#endif  // GARGANTUA_VULKAN_CONTEXT_H
