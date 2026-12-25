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

    VkPipelineCacheCreateInfo cache_info{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    if (vkCreatePipelineCache(impl_->device, &cache_info, nullptr, &impl_->pipeline_cache) != VK_SUCCESS) {
        shutdown(); return RhiStatus::device_error;
    }
    impl_->info.pipeline_cache_ready = true;
    impl_->info.api_version = VK_API_VERSION_1_0;

    VkCommandPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool_info.queueFamilyIndex = impl_->graphics_family;
    if (vkCreateCommandPool(impl_->device, &pool_info, nullptr, &impl_->command_pool) != VK_SUCCESS) {
        shutdown(); return RhiStatus::device_error;
    }
    const auto frame_count = static_cast<std::size_t>(config.max_frames_in_flight);
    impl_->command_buffers.assign(frame_count, VK_NULL_HANDLE);
    VkCommandBufferAllocateInfo command_alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    command_alloc.commandPool = impl_->command_pool;
    command_alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    command_alloc.commandBufferCount = static_cast<std::uint32_t>(frame_count);
    if (vkAllocateCommandBuffers(impl_->device, &command_alloc, impl_->command_buffers.data()) != VK_SUCCESS) {
        shutdown(); return RhiStatus::out_of_memory;
    }
    impl_->in_flight_fences.assign(frame_count, VK_NULL_HANDLE);
    impl_->image_available_semaphores.assign(frame_count, VK_NULL_HANDLE);
    for (std::size_t i = 0; i < frame_count; ++i) {
        VkFenceCreateInfo fence_info{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        if (vkCreateFence(impl_->device, &fence_info, nullptr, &impl_->in_flight_fences[i]) != VK_SUCCESS) {
            shutdown(); return RhiStatus::device_error;
        }
        VkSemaphoreCreateInfo semaphore_info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        if (vkCreateSemaphore(impl_->device, &semaphore_info, nullptr, &impl_->image_available_semaphores[i]) != VK_SUCCESS) {
            shutdown(); return RhiStatus::device_error;
        }
    }

    auto* window = static_cast<ANativeWindow*>(native_window);
    const auto result = resize(static_cast<std::uint32_t>(ANativeWindow_getWidth(window)),
                               static_cast<std::uint32_t>(ANativeWindow_getHeight(window)));
    if (result != RhiStatus::ok) { shutdown(); return result; }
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
    if (vkDeviceWaitIdle(impl_->device) != VK_SUCCESS) return RhiStatus::device_error;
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
    VkSurfaceFormatKHR chosen{};
    bool format_selected = false;
    if (impl_->render_pass != VK_NULL_HANDLE) {
        // Existing ImGui pipelines target the original render pass format.
        for (const auto& f : formats) {
            if (f.format == impl_->surface_format) { chosen = f; format_selected = true; break; }
        }
        if (!format_selected) return RhiStatus::unsupported;
    } else {
        chosen = formats.front();
        for (const auto& f : formats) {
            if (f.format == VK_FORMAT_R8G8B8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                chosen = f; break;
            }
        }
    }
    VkExtent2D extent{};
    if (capabilities.currentExtent.width != UINT32_MAX) extent = capabilities.currentExtent;
    else {
        extent.width = std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0) return RhiStatus::unsupported;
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
        if (vkCreateRenderPass(impl_->device, &render_pass_info, nullptr, &impl_->render_pass) != VK_SUCCESS)
            return RhiStatus::device_error;
        impl_->surface_format = chosen.format;
    }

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
        vkDestroySwapchainKHR(impl_->device, replacement, nullptr);
        impl_->destroy_swapchain_resources();
        return RhiStatus::device_error;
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
        return RhiStatus::out_of_memory;
    }
    if (vkGetSwapchainImagesKHR(impl_->device, replacement, &actual_count, new_images.data()) != VK_SUCCESS) {
        cleanup_new();
        impl_->destroy_swapchain_resources();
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
        if (vkCreateImageView(impl_->device, &view_info, nullptr, &new_views[i]) != VK_SUCCESS) {
            cleanup_new();
            impl_->destroy_swapchain_resources();
            return RhiStatus::device_error;
        }
        VkFramebufferCreateInfo framebuffer_info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        framebuffer_info.renderPass = impl_->render_pass;
        framebuffer_info.attachmentCount = 1;
        framebuffer_info.pAttachments = &new_views[i];
        framebuffer_info.width = extent.width;
        framebuffer_info.height = extent.height;
        framebuffer_info.layers = 1;
        if (vkCreateFramebuffer(impl_->device, &framebuffer_info, nullptr, &new_framebuffers[i]) != VK_SUCCESS) {
            cleanup_new();
            impl_->destroy_swapchain_resources();
            return RhiStatus::device_error;
        }
        VkSemaphoreCreateInfo semaphore_info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        if (vkCreateSemaphore(impl_->device, &semaphore_info, nullptr, &new_render_finished[i]) != VK_SUCCESS) {
            cleanup_new();
            impl_->destroy_swapchain_resources();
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
    return RhiStatus::ok;
#endif
}

RhiStatus VulkanRhi::draw_frame(RhiDrawCallback callback, void* context) noexcept {
#if !defined(LSG_ANDROID_VULKAN)
    (void)callback; (void)context;
    return RhiStatus::unavailable;
#else
    if (!impl_ || !impl_->is_ready || impl_->device == VK_NULL_HANDLE || impl_->swapchain == VK_NULL_HANDLE ||
        impl_->render_pass == VK_NULL_HANDLE || impl_->command_buffers.empty() ||
        impl_->image_available_semaphores.empty() || impl_->in_flight_fences.empty() ||
        impl_->framebuffers.empty() || impl_->render_finished_semaphores.empty())
        return RhiStatus::invalid_argument;
    const auto frame = static_cast<std::size_t>(impl_->current_frame % impl_->command_buffers.size());
    VkFence fence = impl_->in_flight_fences[frame];
    if (vkWaitForFences(impl_->device, 1, &fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS)
        return RhiStatus::device_error;
    std::uint32_t image_index = 0;
    VkResult acquire = vkAcquireNextImageKHR(impl_->device, impl_->swapchain, UINT64_MAX,
                                             impl_->image_available_semaphores[frame], VK_NULL_HANDLE,
                                             &image_index);
    if (acquire == VK_ERROR_OUT_OF_DATE_KHR) return RhiStatus::out_of_date;
    if (acquire != VK_SUCCESS && acquire != VK_SUBOPTIMAL_KHR) return RhiStatus::device_error;
    if (image_index >= impl_->framebuffers.size() || image_index >= impl_->render_finished_semaphores.size())
        return RhiStatus::device_error;

    VkCommandBuffer command_buffer = impl_->command_buffers[frame];
    if (vkResetCommandBuffer(command_buffer, 0) != VK_SUCCESS) return RhiStatus::device_error;
    VkCommandBufferBeginInfo begin_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vkBeginCommandBuffer(command_buffer, &begin_info) != VK_SUCCESS) return RhiStatus::device_error;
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
    if (vkEndCommandBuffer(command_buffer) != VK_SUCCESS) return RhiStatus::device_error;

    if (vkResetFences(impl_->device, 1, &fence) != VK_SUCCESS) return RhiStatus::device_error;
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
    if (vkQueueSubmit(impl_->graphics_queue, 1, &submit, fence) != VK_SUCCESS) return RhiStatus::device_error;
    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &signal_semaphore;
    present.swapchainCount = 1;
    present.pSwapchains = &impl_->swapchain;
    present.pImageIndices = &image_index;
    const VkResult result = vkQueuePresentKHR(impl_->graphics_queue, &present);
    impl_->current_frame = static_cast<std::uint32_t>((frame + 1) % impl_->command_buffers.size());
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) return RhiStatus::out_of_date;
    if (result != VK_SUCCESS) return RhiStatus::device_error;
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
