#include "lsg/editor/touch_input.hpp"

#include <algorithm>

namespace lsg::editor {

TouchGesture::TouchGesture(float ui_scale) noexcept {
    set_ui_scale(ui_scale);
}

void TouchGesture::set_ui_scale(float ui_scale) noexcept {
    if (!(ui_scale > 0.0F)) ui_scale = 1.0F;
    ui_scale = std::clamp(ui_scale, 0.5F, 4.0F);
    slop_ = 10.0F * ui_scale;
}

void TouchGesture::reset() noexcept {
    tracking_ = false;
    scrolling_ = false;
    start_x_ = start_y_ = last_x_ = last_y_ = 0.0F;
}

TouchResult TouchGesture::on_down(float x, float y) noexcept {
    tracking_ = true;
    scrolling_ = false;
    start_x_ = last_x_ = x;
    start_y_ = last_y_ = y;
    TouchResult result{};
    result.position_changed = true;
    result.x = x;
    result.y = y;
    return result;
}

TouchResult TouchGesture::on_move(float x, float y) noexcept {
    if (!tracking_) return {};
    if (!scrolling_) {
        const float dx = x - start_x_;
        const float dy = y - start_y_;
        if (dx * dx + dy * dy <= slop_ * slop_) return {};
        scrolling_ = true;
        TouchResult result{};
        result.action = TouchAction::scroll;
        result.delta_x = x - last_x_;
        result.delta_y = y - last_y_;
        last_x_ = x;
        last_y_ = y;
        return result;
    }
    TouchResult result{};
    result.action = TouchAction::scroll;
    result.delta_x = x - last_x_;
    result.delta_y = y - last_y_;
    last_x_ = x;
    last_y_ = y;
    if (result.delta_x == 0.0F && result.delta_y == 0.0F) return {};
    return result;
}

TouchResult TouchGesture::on_up(float x, float y) noexcept {
    if (!tracking_) return {};
    TouchResult result{};
    if (!scrolling_) {
        result.action = TouchAction::tap;
        result.x = x;
        result.y = y;
    }
    reset();
    return result;
}

TouchResult TouchGesture::on_cancel() noexcept {
    reset();
    return {};
}

} // namespace lsg::editor
