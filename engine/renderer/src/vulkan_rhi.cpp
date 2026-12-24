#include "lsg/renderer/rhi.hpp"

#include <algorithm>
#include <new>
#include <utility>
#include <vector>

#if defined(LSG_ANDROID_VULKAN)
#include <android/native_window.h>
#define VK_USE_PLATFORM_ANDROID_KHR
#include <vulkan/vulkan.h>
#endif

namespace lsg::renderer {

struct VulkanRhi::Impl final {
    RhiInfo info{};
    RhiConfig config{};
    bool is_ready = false;
#if defined(LSG_ANDROID_VULKAN)
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical_device = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkPipelineCache pipeline_cache = VK_NULL_HANDLE;
    VkQueue graphics_queue = VK_NULL_HANDLE;
    std::uint32_t graphics_family = UINT32_MAX;
    std::vector<VkImage> images;
#endif
};

VulkanRhi::VulkanRhi() : impl_(std::make_unique<Impl>()) {}
VulkanRhi::~VulkanRhi() { shutdown(); }
VulkanRhi::VulkanRhi(VulkanRhi&&) noexcept = default;
VulkanRhi& VulkanRhi::operator=(VulkanRhi&& other) noexcept {
    if (this != &other) { shutdown(); impl_ = std::move(other.impl_); }
    return *this;
}

void VulkanRhi::shutdown() noexcept {
    if (!impl_) return;
#if defined(LSG_ANDROID_VULKAN)
    if (impl_->device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(impl_->device);
        if (impl_->pipeline_cache != VK_NULL_HANDLE) vkDestroyPipelineCache(impl_->device, impl_->pipeline_cache, nullptr);
        if (impl_->swapchain != VK_NULL_HANDLE) vkDestroySwapchainKHR(impl_->device, impl_->swapchain, nullptr);
        vkDestroyDevice(impl_->device, nullptr);
    }
    if (impl_->surface != VK_NULL_HANDLE) vkDestroySurfaceKHR(impl_->instance, impl_->surface, nullptr);
    if (impl_->instance != VK_NULL_HANDLE) vkDestroyInstance(impl_->instance, nullptr);
#endif
    impl_->info = {};
    impl_->is_ready = false;
}

RhiStatus VulkanRhi::initialize(void* native_window, const RhiConfig& config) {
    shutdown();
    if (!impl_) {
        try { impl_ = std::make_unique<Impl>(); }
        catch (const std::bad_alloc&) { return RhiStatus::out_of_memory; }
    }
    if (config.max_frames_in_flight == 0 || config.max_frames_in_flight > 4)
        return RhiStatus::invalid_argument;
#if !defined(LSG_ANDROID_VULKAN)
    (void)native_window;
    (void)config;
    return RhiStatus::unavailable;
#else
    if (native_window == nullptr) return RhiStatus::invalid_argument;
    impl_->config = config;
    const char* extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "LSG ENGINE";
    app.applicationVersion = VK_MAKE_API_VERSION(0, 0, 1, 0);
    app.pEngineName = "LSG ENGINE";
    app.engineVersion = VK_MAKE_API_VERSION(0, 0, 1, 0);
    app.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo instance_info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    instance_info.pApplicationInfo = &app;
    instance_info.enabledExtensionCount = 2;
    instance_info.ppEnabledExtensionNames = extensions;
    if (vkCreateInstance(&instance_info, nullptr, &impl_->instance) != VK_SUCCESS) {
        shutdown(); return RhiStatus::unavailable;
    }
    VkAndroidSurfaceCreateInfoKHR surface_info{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    surface_info.window = static_cast<ANativeWindow*>(native_window);
    if (vkCreateAndroidSurfaceKHR(impl_->instance, &surface_info, nullptr, &impl_->surface) != VK_SUCCESS) {
        shutdown(); return RhiStatus::unavailable;
    }
    std::uint32_t device_count = 0;
    if (vkEnumeratePhysicalDevices(impl_->instance, &device_count, nullptr) != VK_SUCCESS || device_count == 0) {
        shutdown(); return RhiStatus::unavailable;
    }
    std::vector<VkPhysicalDevice> devices;
    try { devices.resize(device_count); }
    catch (const std::bad_alloc&) { shutdown(); return RhiStatus::out_of_memory; }
    if (vkEnumeratePhysicalDevices(impl_->instance, &device_count, devices.data()) != VK_SUCCESS) {
        shutdown(); return RhiStatus::device_error;
    }
    for (const auto candidate : devices) {
        std::uint32_t family_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &family_count, nullptr);
        std::vector<VkQueueFamilyProperties> families;
        try { families.resize(family_count); }
        catch (const std::bad_alloc&) { shutdown(); return RhiStatus::out_of_memory; }
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &family_count, families.data());
        for (std::uint32_t i = 0; i < family_count; ++i) {
            VkBool32 present = VK_FALSE;
            if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 &&
                vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, impl_->surface, &present) == VK_SUCCESS && present) {
                impl_->physical_device = candidate; impl_->graphics_family = i; break;
            }
        }
        if (impl_->physical_device != VK_NULL_HANDLE) break;
    }
    if (impl_->physical_device == VK_NULL_HANDLE) { shutdown(); return RhiStatus::unsupported; }
    const float priority = 1.0F;
    VkDeviceQueueCreateInfo queue_info{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queue_info.queueFamilyIndex = impl_->graphics_family; queue_info.queueCount = 1; queue_info.pQueuePriorities = &priority;
    const char* device_extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo device_info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    device_info.queueCreateInfoCount = 1; device_info.pQueueCreateInfos = &queue_info;
    device_info.enabledExtensionCount = 1; device_info.ppEnabledExtensionNames = device_extensions;
    if (vkCreateDevice(impl_->physical_device, &device_info, nullptr, &impl_->device) != VK_SUCCESS) {
        shutdown(); return RhiStatus::unavailable;
    }
    vkGetDeviceQueue(impl_->device, impl_->graphics_family, 0, &impl_->graphics_queue);
    const auto result = resize(ANativeWindow_getWidth(static_cast<ANativeWindow*>(native_window)),
                               ANativeWindow_getHeight(static_cast<ANativeWindow*>(native_window)));
    if (result != RhiStatus::ok) { shutdown(); return result; }
    VkPipelineCacheCreateInfo cache_info{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    if (vkCreatePipelineCache(impl_->device, &cache_info, nullptr, &impl_->pipeline_cache) != VK_SUCCESS) {
        shutdown(); return RhiStatus::device_error;
    }
    impl_->info.pipeline_cache_ready = true;
    impl_->info.api_version = VK_API_VERSION_1_0;
    impl_->is_ready = true;
    return RhiStatus::ok;
#endif
}

RhiStatus VulkanRhi::resize(std::uint32_t width, std::uint32_t height, std::uint32_t transform_hint) {
    (void)transform_hint;
#if !defined(LSG_ANDROID_VULKAN)
    (void)width; (void)height;
    return RhiStatus::unavailable;
#else
    if (!impl_ || impl_->device == VK_NULL_HANDLE || impl_->surface == VK_NULL_HANDLE || width == 0 || height == 0)
        return RhiStatus::invalid_argument;
    VkSurfaceCapabilitiesKHR capabilities{};
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(impl_->physical_device, impl_->surface, &capabilities) != VK_SUCCESS)
        return RhiStatus::device_error;
    std::uint32_t format_count = 0, mode_count = 0;
    if (vkGetPhysicalDeviceSurfaceFormatsKHR(impl_->physical_device, impl_->surface, &format_count, nullptr) != VK_SUCCESS || format_count == 0 ||
        vkGetPhysicalDeviceSurfacePresentModesKHR(impl_->physical_device, impl_->surface, &mode_count, nullptr) != VK_SUCCESS || mode_count == 0)
        return RhiStatus::unsupported;
    std::vector<VkSurfaceFormatKHR> formats;
    try { formats.resize(format_count); } catch (const std::bad_alloc&) { return RhiStatus::out_of_memory; }
    if (vkGetPhysicalDeviceSurfaceFormatsKHR(impl_->physical_device, impl_->surface, &format_count, formats.data()) != VK_SUCCESS)
        return RhiStatus::device_error;
    VkSurfaceFormatKHR chosen = formats.front();
    for (const auto& f : formats) if (f.format == VK_FORMAT_R8G8B8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { chosen = f; break; }
    VkExtent2D extent{};
    if (capabilities.currentExtent.width != UINT32_MAX) extent = capabilities.currentExtent;
    else {
        extent.width = std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0) return RhiStatus::unsupported;
    std::uint32_t image_count = std::max(capabilities.minImageCount, impl_->config.max_frames_in_flight);
    if (capabilities.maxImageCount != 0) image_count = std::min(image_count, capabilities.maxImageCount);
    VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = impl_->surface; info.minImageCount = image_count; info.imageFormat = chosen.format;
    info.imageColorSpace = chosen.colorSpace; info.imageExtent = extent; info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE; info.preTransform = capabilities.currentTransform;
    info.compositeAlpha = (capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) ? VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR : VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    info.presentMode = VK_PRESENT_MODE_FIFO_KHR; info.clipped = VK_TRUE; info.oldSwapchain = impl_->swapchain;
    VkSwapchainKHR replacement = VK_NULL_HANDLE;
    if (vkCreateSwapchainKHR(impl_->device, &info, nullptr, &replacement) != VK_SUCCESS) return RhiStatus::device_error;
    std::uint32_t actual_count = 0;
    if (vkGetSwapchainImagesKHR(impl_->device, replacement, &actual_count, nullptr) != VK_SUCCESS || actual_count == 0) {
        vkDestroySwapchainKHR(impl_->device, replacement, nullptr); return RhiStatus::device_error;
    }
    std::vector<VkImage> images;
    try { images.resize(actual_count); } catch (const std::bad_alloc&) { vkDestroySwapchainKHR(impl_->device, replacement, nullptr); return RhiStatus::out_of_memory; }
    if (vkGetSwapchainImagesKHR(impl_->device, replacement, &actual_count, images.data()) != VK_SUCCESS) {
        vkDestroySwapchainKHR(impl_->device, replacement, nullptr); return RhiStatus::device_error;
    }
    if (impl_->swapchain != VK_NULL_HANDLE) vkDestroySwapchainKHR(impl_->device, impl_->swapchain, nullptr);
    impl_->swapchain = replacement; impl_->images = std::move(images);
    impl_->info.width = extent.width; impl_->info.height = extent.height;
    impl_->info.swapchain_image_count = actual_count;
    return RhiStatus::ok;
#endif
}

bool VulkanRhi::ready() const noexcept { return impl_ && impl_->is_ready; }
RhiInfo VulkanRhi::info() const noexcept { return impl_ ? impl_->info : RhiInfo{}; }

} // namespace lsg::renderer
