#include "lsg/renderer/rhi.hpp"

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <new>
#include <utility>
#include <vector>

#if defined(LSG_ANDROID_VULKAN)
#include <android/native_window.h>
#define VK_USE_PLATFORM_ANDROID_KHR
#include <vulkan/vulkan.h>
#endif

namespace lsg::renderer {

#if defined(LSG_ANDROID_VULKAN)
namespace {
template <typename Handle>
std::uint64_t handle_to_bits(Handle handle) noexcept {
#if defined(VK_USE_64_BIT_PTR_DEFINES) && VK_USE_64_BIT_PTR_DEFINES
    return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(handle));
#else
    return static_cast<std::uint64_t>(handle);
#endif
}
} // namespace
#endif

struct VulkanRhi::Impl final {
    RhiInfo info{};
    RhiConfig config{};
    bool is_ready = false;
    char last_error[192]{};

    void clear_error() noexcept { last_error[0] = '\0'; }

    void set_error(const char* format, ...) noexcept {
        va_list args;
        va_start(args, format);
        std::vsnprintf(last_error, sizeof(last_error), format, args);
        va_end(args);
        last_error[sizeof(last_error) - 1] = '\0';
    }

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
    VkRenderPass render_pass = VK_NULL_HANDLE;
    VkFormat surface_format = VK_FORMAT_UNDEFINED;
    VkCommandPool command_pool = VK_NULL_HANDLE;
    std::vector<VkImageView> image_views;
    std::vector<VkFramebuffer> framebuffers;
    std::vector<VkCommandBuffer> command_buffers;
    std::vector<VkFence> in_flight_fences;
    std::vector<VkSemaphore> image_available_semaphores;
    std::vector<VkSemaphore> render_finished_semaphores;
    std::uint32_t current_frame = 0;

    void destroy_swapchain_resources() noexcept {
        if (device != VK_NULL_HANDLE) {
            for (const auto framebuffer : framebuffers)
                if (framebuffer != VK_NULL_HANDLE) vkDestroyFramebuffer(device, framebuffer, nullptr);
            for (const auto view : image_views)
                if (view != VK_NULL_HANDLE) vkDestroyImageView(device, view, nullptr);
            for (const auto semaphore : render_finished_semaphores)
                if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(device, semaphore, nullptr);
            if (swapchain != VK_NULL_HANDLE) vkDestroySwapchainKHR(device, swapchain, nullptr);
        }
        framebuffers.clear();
        image_views.clear();
        render_finished_semaphores.clear();
        images.clear();
        swapchain = VK_NULL_HANDLE;
    }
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
        (void)vkDeviceWaitIdle(impl_->device);
        impl_->destroy_swapchain_resources();
        for (const auto fence : impl_->in_flight_fences)
            if (fence != VK_NULL_HANDLE) vkDestroyFence(impl_->device, fence, nullptr);
        for (const auto semaphore : impl_->image_available_semaphores)
            if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(impl_->device, semaphore, nullptr);
        impl_->command_buffers.clear();
        impl_->in_flight_fences.clear();
        impl_->image_available_semaphores.clear();
        if (impl_->render_pass != VK_NULL_HANDLE) {
            vkDestroyRenderPass(impl_->device, impl_->render_pass, nullptr);
            impl_->render_pass = VK_NULL_HANDLE;
        }
        if (impl_->pipeline_cache != VK_NULL_HANDLE) {
            vkDestroyPipelineCache(impl_->device, impl_->pipeline_cache, nullptr);
            impl_->pipeline_cache = VK_NULL_HANDLE;
        }
        if (impl_->command_pool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(impl_->device, impl_->command_pool, nullptr);
            impl_->command_pool = VK_NULL_HANDLE;
        }
        vkDestroyDevice(impl_->device, nullptr);
        impl_->device = VK_NULL_HANDLE;
    }
    if (impl_->surface != VK_NULL_HANDLE && impl_->instance != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(impl_->instance, impl_->surface, nullptr);
    }
    impl_->surface = VK_NULL_HANDLE;
    if (impl_->instance != VK_NULL_HANDLE) {
        vkDestroyInstance(impl_->instance, nullptr);
        impl_->instance = VK_NULL_HANDLE;
    }
    impl_->physical_device = VK_NULL_HANDLE;
    impl_->graphics_queue = VK_NULL_HANDLE;
    impl_->graphics_family = UINT32_MAX;
    impl_->surface_format = VK_FORMAT_UNDEFINED;
    impl_->current_frame = 0;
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
    impl_->clear_error();
    if (config.max_frames_in_flight == 0 || config.max_frames_in_flight > 4) {
        impl_->set_error("max_frames_in_flight must be between 1 and 4 (got %u)",
                         config.max_frames_in_flight);
        return RhiStatus::invalid_argument;
    }
#if !defined(LSG_ANDROID_VULKAN)
    (void)native_window;
    (void)config;
    impl_->set_error("Vulkan RHI presentation is only available on Android builds");
    return RhiStatus::unavailable;
#else
    if (native_window == nullptr) {
        impl_->set_error("native window is null");
        return RhiStatus::invalid_argument;
    }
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
    const VkResult instance_result = vkCreateInstance(&instance_info, nullptr, &impl_->instance);
    if (instance_result != VK_SUCCESS) {
        impl_->set_error("vkCreateInstance failed (%d)", static_cast<int>(instance_result));
        shutdown();
        return RhiStatus::unavailable;
    }
    VkAndroidSurfaceCreateInfoKHR surface_info{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    surface_info.window = static_cast<ANativeWindow*>(native_window);
    const VkResult surface_result = vkCreateAndroidSurfaceKHR(impl_->instance, &surface_info, nullptr, &impl_->surface);
    if (surface_result != VK_SUCCESS) {
        impl_->set_error("vkCreateAndroidSurfaceKHR failed (%d)", static_cast<int>(surface_result));
        shutdown();
        return RhiStatus::unavailable;
    }
    std::uint32_t device_count = 0;
    VkResult enumerate_result = vkEnumeratePhysicalDevices(impl_->instance, &device_count, nullptr);
    if (enumerate_result != VK_SUCCESS || device_count == 0) {
        impl_->set_error("no Vulkan physical devices (vkEnumeratePhysicalDevices result %d, count %u)",
                         static_cast<int>(enumerate_result), device_count);
        shutdown();
        return RhiStatus::unavailable;
    }
    std::vector<VkPhysicalDevice> devices;
    try { devices.resize(device_count); }
    catch (const std::bad_alloc&) {
        impl_->set_error("out of memory enumerating Vulkan physical devices");
        shutdown();
        return RhiStatus::out_of_memory;
    }
    enumerate_result = vkEnumeratePhysicalDevices(impl_->instance, &device_count, devices.data());
    if (enumerate_result != VK_SUCCESS) {
        impl_->set_error("vkEnumeratePhysicalDevices(2) failed (%d)", static_cast<int>(enumerate_result));
        shutdown();
        return RhiStatus::device_error;
    }
    for (const auto candidate : devices) {
        std::uint32_t family_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &family_count, nullptr);
        std::vector<VkQueueFamilyProperties> families;
        try { families.resize(family_count); }
        catch (const std::bad_alloc&) {
            impl_->set_error("out of memory querying Vulkan queue families");
            shutdown();
            return RhiStatus::out_of_memory;
        }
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
    if (impl_->physical_device == VK_NULL_HANDLE) {
        impl_->set_error("no graphics queue family supports presenting to the Android surface");
        shutdown();
        return RhiStatus::unsupported;
    }
    const float priority = 1.0F;
    VkDeviceQueueCreateInfo queue_info{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queue_info.queueFamilyIndex = impl_->graphics_family; queue_info.queueCount = 1; queue_info.pQueuePriorities = &priority;
    const char* device_extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo device_info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    device_info.queueCreateInfoCount = 1; device_info.pQueueCreateInfos = &queue_info;
    device_info.enabledExtensionCount = 1; device_info.ppEnabledExtensionNames = device_extensions;
    const VkResult device_result = vkCreateDevice(impl_->physical_device, &device_info, nullptr, &impl_->device);
    if (device_result != VK_SUCCESS) {
        impl_->set_error("vkCreateDevice failed (%d)", static_cast<int>(device_result));
        shutdown();
        return RhiStatus::unavailable;
    }
    vkGetDeviceQueue(impl_->device, impl_->graphics_family, 0, &impl_->graphics_queue);

    VkPipelineCacheCreateInfo cache_info{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    const VkResult cache_result = vkCreatePipelineCache(impl_->device, &cache_info, nullptr, &impl_->pipeline_cache);
    if (cache_result != VK_SUCCESS) {
        impl_->set_error("vkCreatePipelineCache failed (%d)", static_cast<int>(cache_result));
        shutdown();
        return RhiStatus::device_error;
    }
    impl_->info.pipeline_cache_ready = true;
    impl_->info.api_version = VK_API_VERSION_1_0;

    VkCommandPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool_info.queueFamilyIndex = impl_->graphics_family;
    const VkResult pool_result = vkCreateCommandPool(impl_->device, &pool_info, nullptr, &impl_->command_pool);
    if (pool_result != VK_SUCCESS) {
        impl_->set_error("vkCreateCommandPool failed (%d)", static_cast<int>(pool_result));
        shutdown();
        return RhiStatus::device_error;
    }
    const auto frame_count = static_cast<std::size_t>(config.max_frames_in_flight);
    impl_->command_buffers.assign(frame_count, VK_NULL_HANDLE);
    VkCommandBufferAllocateInfo command_alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    command_alloc.commandPool = impl_->command_pool;
    command_alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    command_alloc.commandBufferCount = static_cast<std::uint32_t>(frame_count);
    const VkResult alloc_result = vkAllocateCommandBuffers(impl_->device, &command_alloc, impl_->command_buffers.data());
    if (alloc_result != VK_SUCCESS) {
        impl_->set_error("vkAllocateCommandBuffers failed (%d)", static_cast<int>(alloc_result));
        shutdown();
        return RhiStatus::out_of_memory;
    }
    impl_->in_flight_fences.assign(frame_count, VK_NULL_HANDLE);
    impl_->image_available_semaphores.assign(frame_count, VK_NULL_HANDLE);
    for (std::size_t i = 0; i < frame_count; ++i) {
        VkFenceCreateInfo fence_info{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        const VkResult fence_result = vkCreateFence(impl_->device, &fence_info, nullptr, &impl_->in_flight_fences[i]);
        if (fence_result != VK_SUCCESS) {
            impl_->set_error("vkCreateFence failed (%d)", static_cast<int>(fence_result));
            shutdown();
            return RhiStatus::device_error;
        }
        VkSemaphoreCreateInfo semaphore_info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        const VkResult semaphore_result = vkCreateSemaphore(impl_->device, &semaphore_info, nullptr, &impl_->image_available_semaphores[i]);
        if (semaphore_result != VK_SUCCESS) {
            impl_->set_error("vkCreateSemaphore failed (%d)", static_cast<int>(semaphore_result));
            shutdown();
            return RhiStatus::device_error;
        }
    }

    auto* window = static_cast<ANativeWindow*>(native_window);
    std::int32_t window_width = static_cast<std::int32_t>(config.preferred_width);
    std::int32_t window_height = static_cast<std::int32_t>(config.preferred_height);
    if (window_width <= 0 || window_height <= 0) {
        window_width = ANativeWindow_getWidth(window);
        window_height = ANativeWindow_getHeight(window);
    }
    if (window_width <= 0 || window_height <= 0) {
        impl_->set_error("native window has no valid extent (%dx%d); waiting for surfaceChanged",
                         window_width, window_height);
        shutdown();
        return RhiStatus::invalid_argument;
    }
    const auto result = resize(static_cast<std::uint32_t>(window_width),
                               static_cast<std::uint32_t>(window_height));
    if (result != RhiStatus::ok) { shutdown(); return result; }
    impl_->is_ready = true;
    impl_->clear_error();
    return RhiStatus::ok;
#endif
}

RhiStatus VulkanRhi::resize(std::uint32_t width, std::uint32_t height, std::uint32_t transform_hint) {
    (void)transform_hint;
#if !defined(LSG_ANDROID_VULKAN)
    (void)width; (void)height;
    if (impl_) impl_->set_error("Vulkan RHI presentation is only available on Android builds");
    return RhiStatus::unavailable;
#else
    if (!impl_) return RhiStatus::invalid_argument;
    impl_->clear_error();
    if (impl_->device == VK_NULL_HANDLE || impl_->surface == VK_NULL_HANDLE) {
        impl_->set_error("resize called before Vulkan device/surface initialization");
        return RhiStatus::invalid_argument;
    }
    if (width == 0 || height == 0) {
        impl_->set_error("surface extent is zero (%ux%u)", width, height);
        return RhiStatus::invalid_argument;
    }
    const VkResult idle_result = vkDeviceWaitIdle(impl_->device);
    if (idle_result != VK_SUCCESS) {
        impl_->set_error("vkDeviceWaitIdle during resize failed (%d)", static_cast<int>(idle_result));
        return RhiStatus::device_error;
    }
    VkSurfaceCapabilitiesKHR capabilities{};
    const VkResult capabilities_result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(impl_->physical_device, impl_->surface, &capabilities);
    if (capabilities_result != VK_SUCCESS) {
        impl_->set_error("surface capabilities query failed (%d)", static_cast<int>(capabilities_result));
        return RhiStatus::device_error;
    }
    std::uint32_t format_count = 0, mode_count = 0;
    VkResult formats_result = vkGetPhysicalDeviceSurfaceFormatsKHR(impl_->physical_device, impl_->surface, &format_count, nullptr);
    VkResult modes_result = vkGetPhysicalDeviceSurfacePresentModesKHR(impl_->physical_device, impl_->surface, &mode_count, nullptr);
    if (formats_result != VK_SUCCESS || format_count == 0 || modes_result != VK_SUCCESS || mode_count == 0) {
        impl_->set_error("surface formats/present modes unavailable (formats %d/%u, modes %d/%u)",
                         static_cast<int>(formats_result), format_count,
                         static_cast<int>(modes_result), mode_count);
        return RhiStatus::unsupported;
    }
    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0) {
        impl_->set_error("surface images do not support color attachment usage");
        return RhiStatus::unsupported;
    }
    std::vector<VkSurfaceFormatKHR> formats;
    try { formats.resize(format_count); } catch (const std::bad_alloc&) {
        impl_->set_error("out of memory querying surface formats");
        return RhiStatus::out_of_memory;
    }
    formats_result = vkGetPhysicalDeviceSurfaceFormatsKHR(impl_->physical_device, impl_->surface, &format_count, formats.data());
    if (formats_result != VK_SUCCESS) {
        impl_->set_error("surface format enumeration failed (%d)", static_cast<int>(formats_result));
        return RhiStatus::device_error;
    }
    VkSurfaceFormatKHR chosen{};
    bool format_selected = false;
    if (impl_->render_pass != VK_NULL_HANDLE) {
        // Existing ImGui pipelines target the original render pass format.
        for (const auto& f : formats) {
            if (f.format == impl_->surface_format) { chosen = f; format_selected = true; break; }
        }
        if (!format_selected) {
            impl_->set_error("swapchain no longer supports render pass format %u", static_cast<unsigned>(impl_->surface_format));
            return RhiStatus::unsupported;
        }
    } else if (formats.size() == 1 && formats[0].format == VK_FORMAT_UNDEFINED) {
        // Per Vulkan spec a single undefined format entry means the surface has
        // no preferred format and any valid format may be chosen.
        chosen.format = VK_FORMAT_R8G8B8A8_UNORM;
        chosen.colorSpace = formats[0].colorSpace;
        format_selected = true;
    } else {
        const VkFormat preferred[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_UNORM};
        for (const auto preferred_format : preferred) {
            for (const auto& f : formats) {
                if (f.format == preferred_format && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                    chosen = f; format_selected = true; break;
                }
            }
            if (format_selected) break;
        }
        if (!format_selected) {
            for (const auto& f : formats) {
                if (f.format != VK_FORMAT_UNDEFINED) { chosen = f; format_selected = true; break; }
            }
        }
        if (!format_selected) {
            impl_->set_error("no usable Vulkan surface format reported");
            return RhiStatus::unsupported;
        }
    }
    VkExtent2D extent{};
    if (capabilities.currentExtent.width != UINT32_MAX && capabilities.currentExtent.height != UINT32_MAX) {
        extent = capabilities.currentExtent;
    } else {
        extent.width = std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0) {
        impl_->set_error("surface extent is zero (requested %ux%u)", width, height);
        return RhiStatus::unsupported;
    }
    VkCompositeAlphaFlagBitsKHR composite_alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if ((capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) == 0) {
        if ((capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) != 0)
            composite_alpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
        else if ((capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) != 0)
            composite_alpha = VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
        else if ((capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR) != 0)
            composite_alpha = VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
        else {
            impl_->set_error("no supported swapchain composite alpha mode");
            return RhiStatus::unsupported;
        }
    }
    // Preserve the swapchain image count across resizes: the ImGui Vulkan
    // backend sizes its per-frame vertex buffers from ImageCount at init.
    std::uint32_t image_count = 0;
    if (impl_->info.swapchain_image_count >= 2) {
        image_count = impl_->info.swapchain_image_count;
        if (image_count < capabilities.minImageCount) image_count = capabilities.minImageCount;
        if (capabilities.maxImageCount != 0 && image_count > capabilities.maxImageCount)
            image_count = capabilities.maxImageCount;
    } else {
        image_count = std::max({capabilities.minImageCount, impl_->config.max_frames_in_flight, 2U});
        if (capabilities.maxImageCount != 0)
            image_count = std::min(image_count, capabilities.maxImageCount);
    }
    if (image_count < 2) {
        impl_->set_error("surface allows only %u swapchain images (need at least 2)", image_count);
        return RhiStatus::unsupported;
    }

    if (impl_->render_pass == VK_NULL_HANDLE) {
        VkAttachmentDescription attachment{};
        attachment.format = chosen.format;
        attachment.samples = VK_SAMPLE_COUNT_1_BIT;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        VkAttachmentReference color_ref{};
        color_ref.attachment = 0;
        color_ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &color_ref;
        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.srcAccessMask = 0;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        VkRenderPassCreateInfo render_pass_info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        render_pass_info.attachmentCount = 1;
        render_pass_info.pAttachments = &attachment;
        render_pass_info.subpassCount = 1;
        render_pass_info.pSubpasses = &subpass;
        render_pass_info.dependencyCount = 1;
        render_pass_info.pDependencies = &dependency;
        const VkResult render_pass_result = vkCreateRenderPass(impl_->device, &render_pass_info, nullptr, &impl_->render_pass);
        if (render_pass_result != VK_SUCCESS) {
            impl_->set_error("vkCreateRenderPass failed (%d, format %u)",
                             static_cast<int>(render_pass_result), static_cast<unsigned>(chosen.format));
            return RhiStatus::device_error;
        }
        impl_->surface_format = chosen.format;
    }

    VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = impl_->surface; info.minImageCount = image_count; info.imageFormat = chosen.format;
    info.imageColorSpace = chosen.colorSpace; info.imageExtent = extent; info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE; info.preTransform = capabilities.currentTransform;
    info.compositeAlpha = composite_alpha;
    info.presentMode = VK_PRESENT_MODE_FIFO_KHR; info.clipped = VK_TRUE; info.oldSwapchain = impl_->swapchain;
    VkSwapchainKHR replacement = VK_NULL_HANDLE;
    const VkResult swapchain_result = vkCreateSwapchainKHR(impl_->device, &info, nullptr, &replacement);
    if (swapchain_result != VK_SUCCESS) {
        impl_->set_error("vkCreateSwapchainKHR failed (%d, %ux%u, format %u, images %u)",
                         static_cast<int>(swapchain_result), extent.width, extent.height,
                         static_cast<unsigned>(chosen.format), image_count);
        return RhiStatus::device_error;
    }
    std::uint32_t actual_count = 0;
    if (vkGetSwapchainImagesKHR(impl_->device, replacement, &actual_count, nullptr) != VK_SUCCESS || actual_count == 0) {
        vkDestroySwapchainKHR(impl_->device, replacement, nullptr);
        impl_->destroy_swapchain_resources();
        impl_->set_error("vkGetSwapchainImagesKHR returned no images");
        return RhiStatus::device_error;
    }
    if (actual_count < 2) {
        vkDestroySwapchainKHR(impl_->device, replacement, nullptr);
        impl_->destroy_swapchain_resources();
        impl_->set_error("swapchain returned %u images (need at least 2)", actual_count);
        return RhiStatus::unsupported;
    }
    std::vector<VkImage> new_images;
    std::vector<VkImageView> new_views;
    std::vector<VkFramebuffer> new_framebuffers;
    std::vector<VkSemaphore> new_render_finished;
    auto cleanup_new = [&]() noexcept {
        for (const auto framebuffer : new_framebuffers)
            if (framebuffer != VK_NULL_HANDLE) vkDestroyFramebuffer(impl_->device, framebuffer, nullptr);
        for (const auto view : new_views)
            if (view != VK_NULL_HANDLE) vkDestroyImageView(impl_->device, view, nullptr);
        for (const auto semaphore : new_render_finished)
            if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(impl_->device, semaphore, nullptr);
        if (replacement != VK_NULL_HANDLE) vkDestroySwapchainKHR(impl_->device, replacement, nullptr);
    };
    try {
        new_images.resize(actual_count);
        new_views.assign(actual_count, VK_NULL_HANDLE);
        new_framebuffers.assign(actual_count, VK_NULL_HANDLE);
        new_render_finished.assign(actual_count, VK_NULL_HANDLE);
    } catch (const std::bad_alloc&) {
        cleanup_new();
        impl_->destroy_swapchain_resources();
        impl_->set_error("out of memory allocating swapchain resources");
        return RhiStatus::out_of_memory;
    }
    const VkResult images_result = vkGetSwapchainImagesKHR(impl_->device, replacement, &actual_count, new_images.data());
    if (images_result != VK_SUCCESS) {
        cleanup_new();
        impl_->destroy_swapchain_resources();
        impl_->set_error("vkGetSwapchainImagesKHR(2) failed (%d)", static_cast<int>(images_result));
        return RhiStatus::device_error;
    }
    for (std::uint32_t i = 0; i < actual_count; ++i) {
        VkImageViewCreateInfo view_info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view_info.image = new_images[i];
        view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view_info.format = chosen.format;
        view_info.components = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
                                VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY};
        view_info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        const VkResult view_result = vkCreateImageView(impl_->device, &view_info, nullptr, &new_views[i]);
        if (view_result != VK_SUCCESS) {
            cleanup_new();
            impl_->destroy_swapchain_resources();
            impl_->set_error("vkCreateImageView failed (%d)", static_cast<int>(view_result));
            return RhiStatus::device_error;
        }
        VkFramebufferCreateInfo framebuffer_info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        framebuffer_info.renderPass = impl_->render_pass;
        framebuffer_info.attachmentCount = 1;
        framebuffer_info.pAttachments = &new_views[i];
        framebuffer_info.width = extent.width;
        framebuffer_info.height = extent.height;
        framebuffer_info.layers = 1;
        const VkResult framebuffer_result = vkCreateFramebuffer(impl_->device, &framebuffer_info, nullptr, &new_framebuffers[i]);
        if (framebuffer_result != VK_SUCCESS) {
            cleanup_new();
            impl_->destroy_swapchain_resources();
            impl_->set_error("vkCreateFramebuffer failed (%d)", static_cast<int>(framebuffer_result));
            return RhiStatus::device_error;
        }
        VkSemaphoreCreateInfo semaphore_info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        const VkResult semaphore_result = vkCreateSemaphore(impl_->device, &semaphore_info, nullptr, &new_render_finished[i]);
        if (semaphore_result != VK_SUCCESS) {
            cleanup_new();
            impl_->destroy_swapchain_resources();
            impl_->set_error("vkCreateSemaphore for swapchain failed (%d)", static_cast<int>(semaphore_result));
            return RhiStatus::device_error;
        }
    }

    impl_->destroy_swapchain_resources();
    impl_->swapchain = replacement;
    impl_->images = std::move(new_images);
    impl_->image_views = std::move(new_views);
    impl_->framebuffers = std::move(new_framebuffers);
    impl_->render_finished_semaphores = std::move(new_render_finished);
    impl_->current_frame = 0;
    impl_->info.width = extent.width;
    impl_->info.height = extent.height;
    impl_->info.swapchain_image_count = actual_count;
    impl_->clear_error();
    return RhiStatus::ok;
#endif
}

RhiStatus VulkanRhi::draw_frame(RhiDrawCallback callback, void* context) noexcept {
#if !defined(LSG_ANDROID_VULKAN)
    (void)callback; (void)context;
    if (impl_) impl_->set_error("Vulkan RHI presentation is only available on Android builds");
    return RhiStatus::unavailable;
#else
    if (!impl_) return RhiStatus::invalid_argument;
    impl_->clear_error();
    if (!impl_->is_ready || impl_->device == VK_NULL_HANDLE || impl_->swapchain == VK_NULL_HANDLE ||
        impl_->render_pass == VK_NULL_HANDLE || impl_->command_buffers.empty() ||
        impl_->image_available_semaphores.empty() || impl_->in_flight_fences.empty() ||
        impl_->framebuffers.empty() || impl_->render_finished_semaphores.empty()) {
        impl_->set_error("draw_frame called before Vulkan swapchain initialization completed");
        return RhiStatus::invalid_argument;
    }
    const auto frame = static_cast<std::size_t>(impl_->current_frame % impl_->command_buffers.size());
    VkFence fence = impl_->in_flight_fences[frame];
    const VkResult wait_result = vkWaitForFences(impl_->device, 1, &fence, VK_TRUE, UINT64_MAX);
    if (wait_result != VK_SUCCESS) {
        impl_->set_error("vkWaitForFences failed (%d)", static_cast<int>(wait_result));
        return RhiStatus::device_error;
    }
    std::uint32_t image_index = 0;
    // Finite timeout so surface teardown can join the render thread even if the
    // compositor temporarily stops returning buffers.
    const VkResult acquire = vkAcquireNextImageKHR(impl_->device, impl_->swapchain, 250000000ULL,
                                                   impl_->image_available_semaphores[frame], VK_NULL_HANDLE,
                                                   &image_index);
    if (acquire == VK_TIMEOUT) return RhiStatus::timeout;
    if (acquire == VK_ERROR_OUT_OF_DATE_KHR) return RhiStatus::out_of_date;
    if (acquire != VK_SUCCESS && acquire != VK_SUBOPTIMAL_KHR) {
        impl_->set_error("vkAcquireNextImageKHR failed (%d)", static_cast<int>(acquire));
        return RhiStatus::device_error;
    }
    if (image_index >= impl_->framebuffers.size() || image_index >= impl_->render_finished_semaphores.size()) {
        impl_->set_error("swapchain image index %u out of range", image_index);
        return RhiStatus::device_error;
    }

    VkCommandBuffer command_buffer = impl_->command_buffers[frame];
    VkResult cmd_result = vkResetCommandBuffer(command_buffer, 0);
    if (cmd_result != VK_SUCCESS) {
        impl_->set_error("vkResetCommandBuffer failed (%d)", static_cast<int>(cmd_result));
        return RhiStatus::device_error;
    }
    VkCommandBufferBeginInfo begin_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    cmd_result = vkBeginCommandBuffer(command_buffer, &begin_info);
    if (cmd_result != VK_SUCCESS) {
        impl_->set_error("vkBeginCommandBuffer failed (%d)", static_cast<int>(cmd_result));
        return RhiStatus::device_error;
    }
    VkClearValue clear{};
    clear.color.float32[0] = 0.035F;
    clear.color.float32[1] = 0.040F;
    clear.color.float32[2] = 0.050F;
    clear.color.float32[3] = 1.0F;
    VkRenderPassBeginInfo pass_info{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    pass_info.renderPass = impl_->render_pass;
    pass_info.framebuffer = impl_->framebuffers[image_index];
    pass_info.renderArea.offset = {0, 0};
    pass_info.renderArea.extent = {impl_->info.width, impl_->info.height};
    pass_info.clearValueCount = 1;
    pass_info.pClearValues = &clear;
    vkCmdBeginRenderPass(command_buffer, &pass_info, VK_SUBPASS_CONTENTS_INLINE);
    if (callback != nullptr) callback(context, static_cast<void*>(command_buffer));
    vkCmdEndRenderPass(command_buffer);
    cmd_result = vkEndCommandBuffer(command_buffer);
    if (cmd_result != VK_SUCCESS) {
        impl_->set_error("vkEndCommandBuffer failed (%d)", static_cast<int>(cmd_result));
        return RhiStatus::device_error;
    }

    cmd_result = vkResetFences(impl_->device, 1, &fence);
    if (cmd_result != VK_SUCCESS) {
        impl_->set_error("vkResetFences failed (%d)", static_cast<int>(cmd_result));
        return RhiStatus::device_error;
    }
    const VkSemaphore wait_semaphore = impl_->image_available_semaphores[frame];
    const VkSemaphore signal_semaphore = impl_->render_finished_semaphores[image_index];
    const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &wait_semaphore;
    submit.pWaitDstStageMask = &wait_stage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &command_buffer;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &signal_semaphore;
    const VkResult submit_result = vkQueueSubmit(impl_->graphics_queue, 1, &submit, fence);
    if (submit_result != VK_SUCCESS) {
        impl_->set_error("vkQueueSubmit failed (%d)", static_cast<int>(submit_result));
        return RhiStatus::device_error;
    }
    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &signal_semaphore;
    present.swapchainCount = 1;
    present.pSwapchains = &impl_->swapchain;
    present.pImageIndices = &image_index;
    const VkResult result = vkQueuePresentKHR(impl_->graphics_queue, &present);
    impl_->current_frame = static_cast<std::uint32_t>((frame + 1) % impl_->command_buffers.size());
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) return RhiStatus::out_of_date;
    if (result != VK_SUCCESS) {
        impl_->set_error("vkQueuePresentKHR failed (%d)", static_cast<int>(result));
        return RhiStatus::device_error;
    }
    impl_->clear_error();
    return RhiStatus::ok;
#endif
}

void VulkanRhi::wait_idle() noexcept {
    if (!impl_) return;
#if defined(LSG_ANDROID_VULKAN)
    if (impl_->device != VK_NULL_HANDLE) (void)vkDeviceWaitIdle(impl_->device);
#endif
}

bool VulkanRhi::ready() const noexcept { return impl_ && impl_->is_ready; }
RhiInfo VulkanRhi::info() const noexcept { return impl_ ? impl_->info : RhiInfo{}; }
const char* VulkanRhi::last_error() const noexcept { return impl_ ? impl_->last_error : ""; }

RhiNativeHandles VulkanRhi::native_handles() const noexcept {
    RhiNativeHandles handles{};
#if defined(LSG_ANDROID_VULKAN)
    if (impl_) {
        handles.instance = impl_->instance;
        handles.physical_device = impl_->physical_device;
        handles.device = impl_->device;
        handles.queue = impl_->graphics_queue;
        handles.render_pass = handle_to_bits(impl_->render_pass);
        handles.pipeline_cache = handle_to_bits(impl_->pipeline_cache);
        handles.queue_family = impl_->graphics_family;
        handles.api_version = impl_->info.api_version;
        handles.surface_format = static_cast<std::uint32_t>(impl_->surface_format);
        handles.min_image_count = 2;
        handles.image_count = impl_->info.swapchain_image_count;
    }
#endif
    return handles;
}

} // namespace lsg::renderer
