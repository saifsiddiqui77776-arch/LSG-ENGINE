#include "lsg/editor/editor.hpp"
#include "lsg/editor/touch_input.hpp"
#include "lsg/core/log.hpp"
#include "lsg/platform/platform.hpp"
#include "lsg/renderer/rhi.hpp"

#if defined(__ANDROID__)
#include <android/native_window.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

#if defined(LSG_HAS_IMGUI)
#include <imgui.h>
#include <imgui_impl_android.h>
#include <imgui_impl_vulkan.h>

#include <android/input.h>
#include <android/keycodes.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#endif
#endif

namespace lsg::editor {

#if defined(__ANDROID__)
namespace {

constexpr std::size_t kUiStatusCapacity = 192;

std::mutex g_status_mutex;
char g_status[kUiStatusCapacity] = "STARTING: native UI host not attached yet";

void report_ui_errorf(const char* format, ...) noexcept {
    char buffer[kUiStatusCapacity];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    buffer[kUiStatusCapacity - 1] = '\0';
    {
        std::lock_guard<std::mutex> lock(g_status_mutex);
        std::memcpy(g_status, buffer, sizeof(g_status));
    }
    lsg::core::log_message(lsg::core::LogLevel::error, buffer);
}

#if defined(LSG_HAS_IMGUI)
void update_ui_status(const char* format, ...) noexcept {
    char buffer[kUiStatusCapacity];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    buffer[kUiStatusCapacity - 1] = '\0';
    std::lock_guard<std::mutex> lock(g_status_mutex);
    std::memcpy(g_status, buffer, sizeof(g_status));
}

void report_ui_infof(const char* format, ...) noexcept {
    char buffer[kUiStatusCapacity];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    buffer[kUiStatusCapacity - 1] = '\0';
    {
        std::lock_guard<std::mutex> lock(g_status_mutex);
        std::memcpy(g_status, buffer, sizeof(g_status));
    }
    lsg::core::log_message(lsg::core::LogLevel::info, buffer);
}

void log_ui_info(const char* message) noexcept {
    lsg::core::log_message(lsg::core::LogLevel::info, message);
}

struct UiHostState final {
    std::mutex mutex;
    std::condition_variable cv;
    std::thread thread;
    ANativeWindow* window = nullptr;
    bool paused = false;
    bool stop = false;
    bool resize_requested = false;
    int lifecycle = 0;
};

UiHostState g_host;
std::atomic<bool> g_thread_finished{true};
std::atomic<int> g_imgui_vk_error{0};

struct ThreadFinishGuard final {
    ~ThreadFinishGuard() { g_thread_finished.store(true, std::memory_order_release); }
};

template <typename Handle>
Handle vk_handle_from_bits(std::uint64_t bits) noexcept {
#if defined(VK_USE_64_BIT_PTR_DEFINES) && VK_USE_64_BIT_PTR_DEFINES
    return reinterpret_cast<Handle>(static_cast<std::uintptr_t>(bits));
#else
    return static_cast<Handle>(bits);
#endif
}

void check_vk_result(VkResult error) {
    if (error == VK_SUCCESS) return;
    g_imgui_vk_error.store(static_cast<int>(error), std::memory_order_relaxed);
    char message[128]{};
    std::snprintf(message, sizeof(message), "ERROR: Dear ImGui Vulkan backend error (%d)",
                  static_cast<int>(error));
    update_ui_status("%s", message);
    lsg::core::log_message(lsg::core::LogLevel::error, message);
}

struct EditorUiState final {
    int selected_row = -1;
    float scroll_y = 0.0F;
    float scroll_max = 0.0F;
};

void draw_editor_ui(EditorUiState& state, float ui_scale) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float margin = 4.0F * ui_scale;
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + margin, viewport->WorkPos.y + margin));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x - margin * 2.0F,
                                     viewport->WorkSize.y - margin * 2.0F));
    const ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoCollapse |
                                          ImGuiWindowFlags_NoMove |
                                          ImGuiWindowFlags_NoResize |
                                          ImGuiWindowFlags_NoSavedSettings;
    if (!ImGui::Begin("LSG ENGINE - UI Framework", nullptr, window_flags)) {
        ImGui::End();
        return;
    }

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45F, 0.70F, 1.0F, 1.0F));
    ImGui::TextUnformatted("Dear ImGui docking core + Vulkan renderer + Android touch");
    ImGui::PopStyleColor();
    ImGui::BeginDisabled();
    ImGui::Button("Editor panels and docking layout - Not implemented", ImVec2(-1.0F, 48.0F * ui_scale));
    ImGui::EndDisabled();
    ImGui::Separator();
    ImGui::TextUnformatted("Touch scroll test - tap a row to select, drag to scroll");

    const float footer_space = ImGui::GetFrameHeightWithSpacing();
    float child_height = ImGui::GetContentRegionAvail().y - footer_space;
    if (child_height < 48.0F * ui_scale) child_height = 48.0F * ui_scale;
    if (ImGui::BeginChild("##touch_scroll", ImVec2(0.0F, child_height),
                          ImGuiChildFlags_Borders, ImGuiWindowFlags_AlwaysVerticalScrollbar)) {
        ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0F, 0.5F));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0F * ui_scale, 4.0F * ui_scale));
        for (int row = 0; row < 32; ++row) {
            char label[48]{};
            std::snprintf(label, sizeof(label), "Panel slot %02d", row + 1);
            ImGui::PushID(row);
            if (ImGui::Selectable(label, state.selected_row == row, ImGuiSelectableFlags_None,
                                  ImVec2(0.0F, 48.0F * ui_scale))) {
                state.selected_row = row;
            }
            ImGui::PopID();
        }
        ImGui::PopStyleVar(2);
        state.scroll_y = ImGui::GetScrollY();
        state.scroll_max = ImGui::GetScrollMaxY();
    }
    ImGui::EndChild();
    ImGui::Text("Scroll %.0f / %.0f   |   Selected: %d", state.scroll_y, state.scroll_max,
                state.selected_row + 1);
    ImGui::End();
}

void apply_touch_result(ImGuiIO& io, const TouchResult& result, float ui_scale) noexcept {
    if (result.position_changed) {
        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
        io.AddMousePosEvent(result.x, result.y);
    }
    if (result.action == TouchAction::tap) {
        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
        io.AddMousePosEvent(result.x, result.y);
        io.AddMouseButtonEvent(0, true);
        io.AddMouseButtonEvent(0, false);
    } else if (result.action == TouchAction::scroll) {
        // Match ImGui's vertical wheel step (5 * FontRefSize) so dragging
        // scrolls approximately one pixel per pixel of finger motion.
        const float wheel_step = std::max(1.0F, 5.0F * 13.0F * ui_scale);
        io.AddMouseWheelEvent(0.0F, result.delta_y / wheel_step);
    }
}

void handle_pointer(TouchGesture& gesture, ImGuiIO& io, const lsg::platform::Event& event,
                    float ui_scale) noexcept {
    const std::int32_t action = event.code & AMOTION_EVENT_ACTION_MASK;
    switch (action) {
    case AMOTION_EVENT_ACTION_DOWN:
        apply_touch_result(io, gesture.on_down(static_cast<float>(event.x),
                                               static_cast<float>(event.y)), ui_scale);
        break;
    case AMOTION_EVENT_ACTION_MOVE:
        apply_touch_result(io, gesture.on_move(static_cast<float>(event.x),
                                               static_cast<float>(event.y)), ui_scale);
        break;
    case AMOTION_EVENT_ACTION_UP:
        apply_touch_result(io, gesture.on_up(static_cast<float>(event.x),
                                             static_cast<float>(event.y)), ui_scale);
        break;
    case AMOTION_EVENT_ACTION_CANCEL:
        (void)gesture.on_cancel();
        break;
    default:
        break;
    }
}

ImGuiKey map_android_key(std::int32_t key_code) noexcept {
    switch (key_code) {
    case AKEYCODE_DPAD_UP: return ImGuiKey_UpArrow;
    case AKEYCODE_DPAD_DOWN: return ImGuiKey_DownArrow;
    case AKEYCODE_DPAD_LEFT: return ImGuiKey_LeftArrow;
    case AKEYCODE_DPAD_RIGHT: return ImGuiKey_RightArrow;
    case AKEYCODE_ENTER:
    case AKEYCODE_NUMPAD_ENTER: return ImGuiKey_Enter;
    case AKEYCODE_BACK:
    case AKEYCODE_ESCAPE: return ImGuiKey_Escape;
    case AKEYCODE_SPACE: return ImGuiKey_Space;
    case AKEYCODE_TAB: return ImGuiKey_Tab;
    case AKEYCODE_DEL: return ImGuiKey_Backspace;
    case AKEYCODE_FORWARD_DEL: return ImGuiKey_Delete;
    default: return ImGuiKey_None;
    }
}

void handle_key(ImGuiIO& io, const lsg::platform::Event& event) noexcept {
    const auto key = map_android_key(event.code);
    if (key != ImGuiKey_None) io.AddKeyEvent(key, event.x != 0);
}

void render_imgui_draw_data(void*, void* command_buffer) noexcept {
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(),
                                    static_cast<VkCommandBuffer>(command_buffer));
}

// Waits (paused- and stop-aware) for the Android window to report a non-zero
// size. A fresh SurfaceView may report 0x0 or stale dimensions during
// surfaceCreated until the first surfaceChanged arrives.
bool wait_for_surface_extent(ANativeWindow* window, std::int32_t& width,
                             std::int32_t& height) noexcept {
    for (;;) {
        {
            std::unique_lock<std::mutex> lock(g_host.mutex);
            g_host.cv.wait(lock, [] { return g_host.stop || !g_host.paused; });
            if (g_host.stop) return false;
        }
        width = ANativeWindow_getWidth(window);
        height = ANativeWindow_getHeight(window);
        if (width > 0 && height > 0) return true;
        update_ui_status("WAITING: surface size %dx%d", width, height);
        std::unique_lock<std::mutex> lock(g_host.mutex);
        (void)g_host.cv.wait_for(lock, std::chrono::milliseconds(100), [] {
            return g_host.stop || g_host.resize_requested || g_host.paused;
        });
        if (g_host.stop) return false;
        if (g_host.resize_requested) g_host.resize_requested = false;
    }
}

void render_thread_main(ANativeWindow* window) noexcept {
    ThreadFinishGuard finish_guard;
    const float ui_scale = std::clamp(lsg::platform::display_density(), 1.0F, 4.0F);
    update_ui_status("STARTING: waiting for surface extent (density %.2f)", ui_scale);

    lsg::renderer::VulkanRhi rhi;
    bool rhi_ready = false;
    constexpr int kMaxInitAttempts = 5;
    for (int attempt = 1; attempt <= kMaxInitAttempts; ++attempt) {
        std::int32_t width = 0;
        std::int32_t height = 0;
        if (!wait_for_surface_extent(window, width, height)) return;
        update_ui_status("STARTING: Vulkan init %dx%d (attempt %d)", width, height, attempt);
        const auto rhi_status = rhi.initialize(window, lsg::renderer::RhiConfig{});
        if (rhi_status == lsg::renderer::RhiStatus::ok) {
            rhi_ready = true;
            break;
        }
        const char* detail = rhi.last_error();
        report_ui_errorf("ERROR: Vulkan init failed: %s",
                         detail[0] != '\0' ? detail : "unknown error");
        if (attempt == kMaxInitAttempts) break;
        std::unique_lock<std::mutex> lock(g_host.mutex);
        (void)g_host.cv.wait_for(lock, std::chrono::milliseconds(500), [] {
            return g_host.stop || g_host.resize_requested;
        });
        if (g_host.stop) return;
        if (g_host.resize_requested) g_host.resize_requested = false;
    }
    if (!rhi_ready) {
        // Keep the last error visible on screen; a later surface callback
        // restarts this thread.
        return;
    }

    update_ui_status("STARTING: creating Dear ImGui context");
    g_imgui_vk_error.store(0, std::memory_order_relaxed);
    ImGuiContext* context = ImGui::CreateContext();
    if (context == nullptr) {
        report_ui_errorf("ERROR: ImGui context creation failed");
        rhi.shutdown();
        return;
    }
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_IsTouchScreen;
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    ImFontConfig font_config;
    font_config.SizePixels = 13.0F * ui_scale;
    font_config.OversampleH = 2;
    font_config.OversampleV = 1;
    font_config.PixelSnapH = true;
    io.Fonts->AddFontDefault(&font_config);
    apply_editor_theme(ui_scale);

    const bool platform_ok = ImGui_ImplAndroid_Init(window);
    bool renderer_ok = false;
    if (platform_ok) {
        const auto handles = rhi.native_handles();
        ImGui_ImplVulkan_InitInfo init_info{};
        init_info.ApiVersion = handles.api_version;
        init_info.Instance = static_cast<VkInstance>(handles.instance);
        init_info.PhysicalDevice = static_cast<VkPhysicalDevice>(handles.physical_device);
        init_info.Device = static_cast<VkDevice>(handles.device);
        init_info.QueueFamily = handles.queue_family;
        init_info.Queue = static_cast<VkQueue>(handles.queue);
        init_info.DescriptorPool = VK_NULL_HANDLE;
        init_info.DescriptorPoolSize = 16;
        init_info.RenderPass = vk_handle_from_bits<VkRenderPass>(handles.render_pass);
        init_info.MinImageCount = handles.min_image_count;
        init_info.ImageCount = handles.image_count;
        init_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
        init_info.PipelineCache = vk_handle_from_bits<VkPipelineCache>(handles.pipeline_cache);
        init_info.Subpass = 0;
        init_info.UseDynamicRendering = false;
        init_info.CheckVkResultFn = check_vk_result;
        renderer_ok = ImGui_ImplVulkan_Init(&init_info);
    }
    if (!renderer_ok) {
        const int vk_error = g_imgui_vk_error.load(std::memory_order_relaxed);
        if (vk_error != 0) {
            report_ui_errorf("ERROR: ImGui Vulkan backend init failed (VkResult %d)", vk_error);
        } else {
            report_ui_errorf("ERROR: ImGui backend initialization failed");
        }
        if (platform_ok) ImGui_ImplAndroid_Shutdown();
        ImGui::DestroyContext(context);
        rhi.shutdown();
        return;
    }
    const int init_vk_error = g_imgui_vk_error.load(std::memory_order_relaxed);
    if (init_vk_error != 0) {
        report_ui_errorf("ERROR: ImGui Vulkan backend init reported VkResult %d", init_vk_error);
    } else {
        update_ui_status("STARTING: waiting for first frame");
        log_ui_info("UI host: Dear ImGui Vulkan window initialized");
    }

    TouchGesture touch(ui_scale);
    EditorUiState state{};
    bool resize_needed = false;
    bool force_resize = false;
    bool announced_ready = false;
    bool running = true;
    auto next_frame = std::chrono::steady_clock::now();

    while (running) {
        {
            std::unique_lock<std::mutex> lock(g_host.mutex);
            g_host.cv.wait(lock, [] { return g_host.stop || !g_host.paused; });
            if (g_host.stop) {
                running = false;
                break;
            }
            if (g_host.resize_requested) {
                g_host.resize_requested = false;
                resize_needed = true;
                force_resize = false;
            }
        }

        lsg::platform::Event event{};
        while (lsg::platform::poll_event(event)) {
            switch (event.type) {
            case lsg::platform::EventType::surface_changed:
                resize_needed = true;
                force_resize = false;
                break;
            case lsg::platform::EventType::pointer:
                handle_pointer(touch, io, event, ui_scale);
                break;
            case lsg::platform::EventType::key:
                handle_key(io, event);
                break;
            default:
                break;
            }
        }

        if (resize_needed) {
            const bool forced = force_resize;
            resize_needed = false;
            force_resize = false;
            std::int32_t width = ANativeWindow_getWidth(window);
            std::int32_t height = ANativeWindow_getHeight(window);
            if (width <= 0 || height <= 0) {
                const auto extent = lsg::platform::surface_extent();
                width = extent.width;
                height = extent.height;
            }
            if (width <= 0 || height <= 0) {
                update_ui_status("WAITING: surface size %dx%d", width, height);
                std::unique_lock<std::mutex> lock(g_host.mutex);
                (void)g_host.cv.wait_for(lock, std::chrono::milliseconds(50), [] {
                    return g_host.stop || g_host.paused || g_host.resize_requested;
                });
                resize_needed = true;
                force_resize = forced;
                continue;
            }
            const auto current_info = rhi.info();
            const bool same_extent =
                static_cast<std::uint32_t>(width) == current_info.width &&
                static_cast<std::uint32_t>(height) == current_info.height;
            if (forced || !same_extent) {
                const auto status = rhi.resize(static_cast<std::uint32_t>(width),
                                               static_cast<std::uint32_t>(height));
                if (status != lsg::renderer::RhiStatus::ok) {
                    const char* detail = rhi.last_error();
                    report_ui_errorf("ERROR: Vulkan resize failed: %s",
                                     detail[0] != '\0' ? detail : "unknown error");
                    running = false;
                    break;
                }
                announced_ready = false;
                update_ui_status("STARTING: resized to %ux%u", width, height);
            }
        }

        const auto now = std::chrono::steady_clock::now();
        if (next_frame > now) {
            std::unique_lock<std::mutex> lock(g_host.mutex);
            (void)g_host.cv.wait_until(lock, next_frame,
                                       [] { return g_host.stop || g_host.paused; });
            if (g_host.stop) {
                running = false;
                break;
            }
            if (g_host.paused) continue;
        }
        next_frame = std::chrono::steady_clock::now() + std::chrono::milliseconds(16);

        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplAndroid_NewFrame();
        io.DeltaTime = std::clamp(io.DeltaTime, 1.0F / 1000.0F, 0.1F);
        ImGui::NewFrame();
        draw_editor_ui(state, ui_scale);
        ImGui::Render();

        const auto draw_status = rhi.draw_frame(&render_imgui_draw_data, nullptr);
        if (draw_status == lsg::renderer::RhiStatus::out_of_date) {
            resize_needed = true;
            force_resize = true;
        } else if (draw_status == lsg::renderer::RhiStatus::timeout) {
            // No swapchain image available within the acquire timeout. Not
            // fatal: retry on the next frame instead of exiting the thread.
            if (!announced_ready && g_imgui_vk_error.load(std::memory_order_relaxed) == 0) {
                update_ui_status("WAITING: swapchain image timeout");
            }
        } else if (draw_status != lsg::renderer::RhiStatus::ok) {
            const char* detail = rhi.last_error();
            report_ui_errorf("ERROR: Vulkan frame draw failed: %s",
                             detail[0] != '\0' ? detail : "unknown error");
            running = false;
        } else {
            const int vk_error = g_imgui_vk_error.load(std::memory_order_relaxed);
            if (vk_error == 0 && !announced_ready) {
                announced_ready = true;
                const auto info = rhi.info();
                report_ui_infof("READY %ux%u img=%u", info.width, info.height,
                                info.swapchain_image_count);
            }
        }
    }

    rhi.wait_idle();
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplAndroid_Shutdown();
    ImGui::DestroyContext(context);
    rhi.shutdown();
    log_ui_info("UI host: Dear ImGui render thread stopped");
}

void stop_render_thread(ANativeWindow*& old_window) noexcept {
    std::thread to_join;
    old_window = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_host.mutex);
        g_host.resize_requested = false;
        if (!g_host.thread.joinable()) {
            old_window = g_host.window;
            g_host.window = nullptr;
            return;
        }
        g_host.stop = true;
        g_host.paused = false;
        g_host.cv.notify_all();
        to_join = std::move(g_host.thread);
        old_window = g_host.window;
        g_host.window = nullptr;
    }
    if (to_join.joinable()) to_join.join();
}
#endif // LSG_HAS_IMGUI

} // namespace

const char* android_ui_status() noexcept {
    static thread_local char buffer[kUiStatusCapacity];
    std::lock_guard<std::mutex> lock(g_status_mutex);
    std::memcpy(buffer, g_status, sizeof(buffer));
    return buffer;
}

void android_ui_attach_surface(ANativeWindow* window) noexcept {
    if (window == nullptr) return;
#if defined(LSG_HAS_IMGUI)
    bool need_restart = false;
    {
        std::lock_guard<std::mutex> lock(g_host.mutex);
        if (g_host.thread.joinable()) {
            if (g_host.window == window && !g_thread_finished.load(std::memory_order_acquire)) {
                g_host.resize_requested = true;
                g_host.cv.notify_all();
                return;
            }
            need_restart = true;
        }
    }
    if (need_restart) {
        ANativeWindow* old_window = nullptr;
        stop_render_thread(old_window);
        if (old_window != nullptr) ANativeWindow_release(old_window);
    }
    update_ui_status("STARTING: attaching native surface");
    {
        std::lock_guard<std::mutex> lock(g_host.mutex);
        ANativeWindow_acquire(window);
        g_host.window = window;
        g_host.stop = false;
        g_host.paused = (g_host.lifecycle != 0);
        g_host.resize_requested = false;
        g_thread_finished.store(false, std::memory_order_release);
        try {
            g_host.thread = std::thread(render_thread_main, window);
        } catch (...) {
            g_thread_finished.store(true, std::memory_order_release);
            g_host.window = nullptr;
            ANativeWindow_release(window);
            report_ui_errorf("ERROR: failed to create UI render thread");
        }
    }
#else
    (void)window;
    report_ui_errorf("ERROR: Dear ImGui UI framework is not enabled in this build");
#endif
}

void android_ui_detach_surface() noexcept {
#if defined(LSG_HAS_IMGUI)
    ANativeWindow* old_window = nullptr;
    stop_render_thread(old_window);
    if (old_window != nullptr) ANativeWindow_release(old_window);
#endif
}

void android_ui_set_lifecycle(std::int32_t state) noexcept {
#if defined(LSG_HAS_IMGUI)
    std::lock_guard<std::mutex> lock(g_host.mutex);
    g_host.lifecycle = state;
    const bool should_pause = state != 0;
    if (g_host.paused != should_pause) {
        g_host.paused = should_pause;
        g_host.cv.notify_all();
    }
#else
    (void)state;
#endif
}

#else
void editor_app_host_stub() noexcept {}
#endif

} // namespace lsg::editor
