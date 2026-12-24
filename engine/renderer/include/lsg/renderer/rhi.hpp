#pragma once

#include <cstdint>
#include <memory>

namespace lsg::renderer {

enum class RhiStatus : std::uint8_t {
    ok, invalid_argument, unavailable, unsupported, out_of_memory, device_error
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

// Owns Vulkan instance/device/surface/swapchain/cache where available.
// The native window remains owned by Android; pass a live ANativeWindow* on
// Android. This foundation does not submit rendering work or implement device
// loss recovery. Calls must be serialized by the caller (no internal thread).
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
    void shutdown() noexcept;
    [[nodiscard]] bool ready() const noexcept;
    [[nodiscard]] RhiInfo info() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace lsg::renderer
