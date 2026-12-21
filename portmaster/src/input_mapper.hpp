#pragma once

#include <cstdint>
#include <optional>

namespace localtv {

enum class InputAction {
    None,
    ChannelUp,
    ChannelDown,
    GridUp,
    GridDown,
    GridSelect,
    GridToggle,
    GridClose,
    VideoNext,
    VideoPrev,
    TogglePause,
    VolumeUp,
    VolumeDown,
    ToggleMute,
    Quit
};

class InputMapper {
public:
    explicit InputMapper(float stick_deadzone = 0.45f,
                         uint32_t repeat_delay_ms = 350,
                         uint32_t repeat_interval_ms = 120);

    float deadzone() const { return deadzone_; }

    // Tracks SELECT + START simultaneous press for standard PortMaster exit.
    InputAction on_select_state(bool pressed);
    InputAction on_start_state(bool pressed);

    // Evaluates normalized analog vertical axis [-1.0, 1.0] with deadzone & key repeat.
    // Negative = Up (GridUp), Positive = Down (GridDown).
    InputAction update_vertical_axis(float normalized_y, uint32_t now_ms);

    // Evaluates analog horizontal axis [-1.0, 1.0] (not repeating; ignores drift).
    int classify_axis_direction(float normalized_value) const;

    // Edge-triggered analog triggers [0.0, 1.0] with hysteresis so one pull fires once.
    InputAction update_left_trigger(float normalized_value);
    InputAction update_right_trigger(float normalized_value);

private:
    float deadzone_;
    uint32_t repeat_delay_ms_;
    uint32_t repeat_interval_ms_;

    bool select_held_ = false;
    bool start_held_ = false;
    bool left_trigger_held_ = false;
    bool right_trigger_held_ = false;

    int active_v_dir_ = 0;  // -1 up, 0 neutral, +1 down
    uint32_t v_next_repeat_ms_ = 0;
};

}  // namespace localtv
