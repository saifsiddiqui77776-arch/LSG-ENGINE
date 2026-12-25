#pragma once

#include <cstdint>
#include <memory>

namespace lsg::renderer {

enum class RhiStatus : std::uint8_t {
    ok, invalid_argument, unavailable, unsupported, out_of_memory, device_error, out_of_date,
    // Acquire timed out without an image becoming available; not fatal, retry next frame.
    timeout
};

struct RhiConfig final {
    std::uint32_t preferred_width = 0;
    std::uint32_t preferred_height = 0;
    std::uint32_t max_frames_in_flight = 2;
};

struct RhiInfo final {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t swapchain_image_count = 0;
    std::uint32_t api_version = 0;
    bool pipeline_cache_ready = false;
};

// Handles for backends such as Dear ImGui that need the raw Vulkan objects.
// Dispatchable handles stay pointers; non-dispatchable handles are stored as
// 64-bit bits so 32-bit Android ABIs keep the full Vulkan handle value.
// The VulkanRhi retains ownership; all values are zero/null on non-Android builds.
struct RhiNativeHandles final {
    void* instance = nullptr;
    void* physical_device = nullptr;
    void* device = nullptr;
    void* queue = nullptr;
    std::uint64_t render_pass = 0;
    std::uint64_t pipeline_cache = 0;
    std::uint32_t queue_family = 0;
    std::uint32_t api_version = 0;
    std::uint32_t surface_format = 0;
    std::uint32_t min_image_count = 0;
    std::uint32_t image_count = 0;
};

using RhiDrawCallback = void (*)(void* context, void* command_buffer);

// Owns Vulkan instance/device/surface/swapchain/cache and a minimal
// clear-screen presentation path for the editor UI backend. The native window
// remains owned by Android; pass a live ANativeWindow* on Android. Calls must
// be serialized by the caller (no internal thread). Device loss recovery and
// scene rendering remain unimplemented.
class VulkanRhi final {
public:
    VulkanRhi();
    ~VulkanRhi();
    VulkanRhi(const VulkanRhi&) = delete;
    VulkanRhi& operator=(const VulkanRhi&) = delete;
    VulkanRhi(VulkanRhi&&) noexcept;
    VulkanRhi& operator=(VulkanRhi&&) noexcept;

    [[nodiscard]] RhiStatus initialize(void* native_window, const RhiConfig& config = {});
    [[nodiscard]] RhiStatus resize(std::uint32_t width, std::uint32_t height,
                                   std::uint32_t transform_hint = 0);
    // Acquires a swapchain image, clears it, invokes the draw callback inside
    // the render pass, and presents the frame. May return out_of_date (resize
    // and retry) or timeout (no image was available within the acquire timeout;
    // retry the next frame).
    [[nodiscard]] RhiStatus draw_frame(RhiDrawCallback callback, void* context) noexcept;
    void wait_idle() noexcept;
    void shutdown() noexcept;
    [[nodiscard]] bool ready() const noexcept;
    [[nodiscard]] RhiInfo info() const noexcept;
    // Human-readable detail for the last failed initialize/resize/draw_frame;
    // empty when the last operation succeeded.
    [[nodiscard]] const char* last_error() const noexcept;
    [[nodiscard]] RhiNativeHandles native_handles() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace lsg::renderer
