#pragma once

#include <cstdint>

namespace lsg::editor {

enum class TouchAction : std::uint8_t { none, tap, scroll };

struct TouchResult final {
    TouchAction action = TouchAction::none;
    bool position_changed = false;
    float x = 0.0F;
    float y = 0.0F;
    float delta_x = 0.0F;
    float delta_y = 0.0F;
};

// Converts one-finger touch motion into tap and drag-scroll gestures.
// A tap is only emitted on release; once movement exceeds the touch slop the
// gesture becomes a scroll and never produces a tap (avoids accidental clicks
// while scrolling a touch list).
class TouchGesture final {
public:
    explicit TouchGesture(float ui_scale = 1.0F) noexcept;

    void set_ui_scale(float ui_scale) noexcept;
    void reset() noexcept;

    [[nodiscard]] TouchResult on_down(float x, float y) noexcept;
    [[nodiscard]] TouchResult on_move(float x, float y) noexcept;
    [[nodiscard]] TouchResult on_up(float x, float y) noexcept;
    [[nodiscard]] TouchResult on_cancel() noexcept;

    [[nodiscard]] bool tracking() const noexcept { return tracking_; }
    [[nodiscard]] bool scrolling() const noexcept { return scrolling_; }
    [[nodiscard]] float slop() const noexcept { return slop_; }

private:
    float slop_ = 10.0F;
    float start_x_ = 0.0F;
    float start_y_ = 0.0F;
    float last_x_ = 0.0F;
    float last_y_ = 0.0F;
    bool tracking_ = false;
    bool scrolling_ = false;
};

} // namespace lsg::editor
