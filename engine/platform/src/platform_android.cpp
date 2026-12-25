#include "lsg/platform/platform.hpp"

#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <android/log.h>

#include <atomic>
#include <cmath>

namespace lsg::platform {
namespace {
EventQueue<256> g_events;
std::mutex g_surface_mutex;
SurfaceExtent g_extent{};
ANativeWindow* g_window = nullptr;
char g_storage_directory[512]{};
std::atomic<float> g_display_density{1.0F};

void enqueue(Event event) noexcept {
    if (!g_events.publish(event))
        __android_log_write(ANDROID_LOG_WARN, "LSGPlatform", "platform event queue full");
}
} // namespace

void set_storage_directory(const char* path) noexcept {
    if (path == nullptr) return;
    std::size_t i = 0;
    for (; i + 1 < sizeof(g_storage_directory) && path[i] != '\0'; ++i)
        g_storage_directory[i] = path[i];
    g_storage_directory[i] = '\0';
}
void set_lifecycle_state(LifecycleState state) noexcept {
    enqueue({EventType::lifecycle, static_cast<std::int32_t>(state)});
}
void set_surface(ANativeWindow* window) noexcept {
    std::lock_guard<std::mutex> lock(g_surface_mutex);
    if (window != nullptr) ANativeWindow_acquire(window);
    if (g_window != nullptr) ANativeWindow_release(g_window);
    g_window = window;
    if (window == nullptr) {
        g_extent = {};
        enqueue({EventType::surface_destroyed});
        return;
    }
    g_extent = {ANativeWindow_getWidth(window), ANativeWindow_getHeight(window)};
    enqueue({EventType::surface_changed, 0, g_extent.width, g_extent.height});
}
void pointer_event(std::int32_t action, std::int32_t x, std::int32_t y,
                   float pressure) noexcept {
    enqueue({EventType::pointer, action, x, y, pressure});
}
void key_event(std::int32_t key_code, bool down) noexcept {
    enqueue({EventType::key, key_code, down ? 1 : 0});
}
bool poll_event(Event& event) noexcept { return g_events.poll(event); }
SurfaceExtent surface_extent() noexcept {
    std::lock_guard<std::mutex> lock(g_surface_mutex);
    return g_extent;
}
const char* storage_directory() noexcept { return g_storage_directory; }
void set_display_density(float density) noexcept {
    if (!std::isfinite(density) || density <= 0.0F) return;
    if (density < 0.5F) density = 0.5F;
    if (density > 4.0F) density = 4.0F;
    g_display_density.store(density, std::memory_order_relaxed);
}
float display_density() noexcept {
    return g_display_density.load(std::memory_order_relaxed);
}
} // namespace lsg::platform
