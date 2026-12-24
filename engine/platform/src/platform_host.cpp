#include "lsg/platform/platform.hpp"

namespace lsg::platform {
namespace {
EventQueue<256> events;
SurfaceExtent extent{};
}
bool poll_event(Event& event) noexcept { return events.poll(event); }
SurfaceExtent surface_extent() noexcept { return extent; }
const char* storage_directory() noexcept { return ""; }
} // namespace lsg::platform
