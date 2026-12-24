#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace lsg::platform {

struct SurfaceExtent final {
    std::int32_t width = 0;
    std::int32_t height = 0;
};

enum class EventType : std::uint8_t {
    lifecycle,
    surface_changed,
    surface_destroyed,
    pointer,
    key,
};

enum class LifecycleState : std::uint8_t { resumed, paused, stopped };

struct Event final {
    EventType type = EventType::lifecycle;
    std::int32_t code = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
    float pressure = 0.0F;
};

// Fixed-capacity event queue: Android callbacks publish, the engine thread polls.
// On overflow, publish returns false; existing events are never overwritten.
template <std::size_t Capacity>
class EventQueue final {
    static_assert(Capacity > 0);
public:
    [[nodiscard]] bool publish(const Event& event) noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (size_ == Capacity) return false;
        events_[(head_ + size_) % Capacity] = event;
        ++size_;
        return true;
    }

    [[nodiscard]] bool poll(Event& event) noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (size_ == 0) return false;
        event = events_[head_];
        head_ = (head_ + 1) % Capacity;
        --size_;
        return true;
    }

    [[nodiscard]] std::size_t pending() const noexcept {
        const std::lock_guard<std::mutex> lock(mutex_);
        return size_;
    }
    [[nodiscard]] static constexpr std::size_t capacity() noexcept { return Capacity; }

private:
    mutable std::mutex mutex_;
    std::array<Event, Capacity> events_{};
    std::size_t head_ = 0;
    std::size_t size_ = 0;
};

} // namespace lsg::platform
