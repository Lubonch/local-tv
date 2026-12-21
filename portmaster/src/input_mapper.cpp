#include "input_mapper.hpp"

#include <algorithm>
#include <cmath>

namespace localtv {

InputMapper::InputMapper(float stick_deadzone,
                         uint32_t repeat_delay_ms,
                         uint32_t repeat_interval_ms)
    : deadzone_(std::clamp(stick_deadzone, 0.40f, 0.90f)),
      repeat_delay_ms_(repeat_delay_ms),
      repeat_interval_ms_(repeat_interval_ms) {}

InputAction InputMapper::on_select_state(bool pressed) {
    select_held_ = pressed;
    if (select_held_ && start_held_) {
        return InputAction::Quit;
    }
    return InputAction::None;
}

InputAction InputMapper::on_start_state(bool pressed) {
    start_held_ = pressed;
    if (select_held_ && start_held_) {
        return InputAction::Quit;
    }
    return InputAction::None;
}

int InputMapper::classify_axis_direction(float normalized_value) const {
    if (std::abs(normalized_value) < deadzone_) {
        return 0;
    }
    return (normalized_value < 0.0f) ? -1 : 1;
}

InputAction InputMapper::update_vertical_axis(float normalized_y, uint32_t now_ms) {
    const int dir = classify_axis_direction(normalized_y);
    if (dir == 0) {
        active_v_dir_ = 0;
        v_next_repeat_ms_ = 0;
        return InputAction::None;
    }

    if (dir != active_v_dir_) {
        active_v_dir_ = dir;
        v_next_repeat_ms_ = now_ms + repeat_delay_ms_;
        return (dir < 0) ? InputAction::GridUp : InputAction::GridDown;
    }

    if (now_ms >= v_next_repeat_ms_) {
        v_next_repeat_ms_ = now_ms + repeat_interval_ms_;
        return (dir < 0) ? InputAction::GridUp : InputAction::GridDown;
    }

    return InputAction::None;
}

InputAction InputMapper::update_left_trigger(float normalized_value) {
    if (!left_trigger_held_ && normalized_value >= 0.60f) {
        left_trigger_held_ = true;
        return InputAction::VideoPrev;
    }
    if (left_trigger_held_ && normalized_value <= 0.30f) {
        left_trigger_held_ = false;
    }
    return InputAction::None;
}

InputAction InputMapper::update_right_trigger(float normalized_value) {
    if (!right_trigger_held_ && normalized_value >= 0.60f) {
        right_trigger_held_ = true;
        return InputAction::VideoNext;
    }
    if (right_trigger_held_ && normalized_value <= 0.30f) {
        right_trigger_held_ = false;
    }
    return InputAction::None;
}

}  // namespace localtv
