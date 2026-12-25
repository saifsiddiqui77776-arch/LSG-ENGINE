#include "lsg/platform/platform.hpp"

#include <atomic>
#include <cmath>

namespace lsg::platform {
namespace {
EventQueue<256> events;
SurfaceExtent extent{};
std::atomic<float> g_display_density{1.0F};
}
bool poll_event(Event& event) noexcept { return events.poll(event); }
SurfaceExtent surface_extent() noexcept { return extent; }
const char* storage_directory() noexcept { return ""; }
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
