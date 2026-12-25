#include "lsg/editor/editor.hpp"
#include "lsg/editor/touch_input.hpp"
#include "lsg/core/log.hpp"
#include "lsg/platform/platform.hpp"
#include "lsg/renderer/rhi.hpp"

#if defined(__ANDROID__)
#include <android/native_window.h>
#include <atomic>
#include <condition_variable>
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
#include <chrono>
#include <cstdio>
#endif
#endif

namespace lsg::editor {

#if defined(__ANDROID__)
#if defined(LSG_HAS_IMGUI)
namespace {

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

void log_error(const char* message) noexcept {
    lsg::core::log_message(lsg::core::LogLevel::error, message);
}

void log_info(const char* message) noexcept {
    lsg::core::log_message(lsg::core::LogLevel::info, message);
}

void check_vk_result(VkResult error) {
    if (error != VK_SUCCESS) {
        char message[96]{};
        std::snprintf(message, sizeof(message), "Dear ImGui Vulkan backend error: %d",
                      static_cast<int>(error));
        log_error(message);
    }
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

void render_thread_main(ANativeWindow* window) noexcept {
    ThreadFinishGuard finish_guard;
    const float ui_scale = std::clamp(lsg::platform::display_density(), 1.0F, 4.0F);

    lsg::renderer::VulkanRhi rhi;
    const auto rhi_status = rhi.initialize(window, lsg::renderer::RhiConfig{});
    if (rhi_status != lsg::renderer::RhiStatus::ok) {
        log_error("UI host: Vulkan RHI initialization failed");
        return;
    }

    ImGuiContext* context = ImGui::CreateContext();
    if (context == nullptr) {
        log_error("UI host: ImGui context creation failed");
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
        log_error("UI host: Dear ImGui Vulkan backend initialization failed");
        if (platform_ok) ImGui_ImplAndroid_Shutdown();
        ImGui::DestroyContext(context);
        rhi.shutdown();
        return;
    }

    log_info("UI host: Dear ImGui Vulkan window ready");
    TouchGesture touch(ui_scale);
    EditorUiState state{};
    bool resize_needed = false;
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
            }
        }

        lsg::platform::Event event{};
        while (lsg::platform::poll_event(event)) {
            switch (event.type) {
            case lsg::platform::EventType::surface_changed:
                resize_needed = true;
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
            resize_needed = false;
            const auto extent = lsg::platform::surface_extent();
            if (extent.width > 0 && extent.height > 0) {
                const auto status = rhi.resize(static_cast<std::uint32_t>(extent.width),
                                               static_cast<std::uint32_t>(extent.height));
                if (status != lsg::renderer::RhiStatus::ok) {
                    log_error("UI host: Vulkan swapchain resize failed");
                    running = false;
                    break;
                }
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
        } else if (draw_status != lsg::renderer::RhiStatus::ok) {
            log_error("UI host: Vulkan frame draw failed");
            running = false;
        }
    }

    rhi.wait_idle();
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplAndroid_Shutdown();
    ImGui::DestroyContext(context);
    rhi.shutdown();
    log_info("UI host: Dear ImGui render thread stopped");
}

void stop_render_thread(ANativeWindow*& old_window) noexcept {
    std::thread to_join;
    old_window = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_host.mutex);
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

} // namespace
#endif // LSG_HAS_IMGUI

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
            log_error("UI host: failed to create render thread");
        }
    }
#else
    (void)window;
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
