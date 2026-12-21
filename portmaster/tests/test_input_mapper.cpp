#include "input_mapper.hpp"
#include "test_framework.hpp"

using namespace localtv;

TEST_CASE(input_mapper_filters_stick_drift_and_repeats_deliberately) {
    InputMapper mapper(0.45f, 350, 120);

    // Drift below deadzone must produce None
    EXPECT_TRUE(mapper.update_vertical_axis(0.25f, 100) == InputAction::None);
    EXPECT_TRUE(mapper.update_vertical_axis(-0.44f, 200) == InputAction::None);

    // Intentional push down triggers immediately
    EXPECT_TRUE(mapper.update_vertical_axis(0.80f, 1000) == InputAction::GridDown);
    // Before repeat delay (350ms): no repeat
    EXPECT_TRUE(mapper.update_vertical_axis(0.80f, 1200) == InputAction::None);
    // At 1350ms: repeat fires
    EXPECT_TRUE(mapper.update_vertical_axis(0.80f, 1350) == InputAction::GridDown);
    // Next repeat after 120ms
    EXPECT_TRUE(mapper.update_vertical_axis(0.80f, 1470) == InputAction::GridDown);

    // Release resets state
    EXPECT_TRUE(mapper.update_vertical_axis(0.0f, 1500) == InputAction::None);
    EXPECT_TRUE(mapper.update_vertical_axis(-0.90f, 1510) == InputAction::GridUp);
}

TEST_CASE(input_mapper_select_start_combo_quits) {
    InputMapper mapper;
    EXPECT_TRUE(mapper.on_select_state(true) == InputAction::None);
    EXPECT_TRUE(mapper.on_start_state(true) == InputAction::Quit);
    EXPECT_TRUE(mapper.on_start_state(false) == InputAction::None);
    EXPECT_TRUE(mapper.on_select_state(false) == InputAction::None);
}

TEST_CASE(input_mapper_triggers_are_edge_triggered_with_hysteresis) {
    InputMapper mapper;
    EXPECT_TRUE(mapper.update_right_trigger(0.30f) == InputAction::None);
    EXPECT_TRUE(mapper.update_right_trigger(0.65f) == InputAction::VideoNext);
    // Holding or fluctuating above release threshold does not re-trigger
    EXPECT_TRUE(mapper.update_right_trigger(0.95f) == InputAction::None);
    EXPECT_TRUE(mapper.update_right_trigger(0.45f) == InputAction::None);
    // Releasing below 0.30 re-arms trigger
    EXPECT_TRUE(mapper.update_right_trigger(0.20f) == InputAction::None);
    EXPECT_TRUE(mapper.update_right_trigger(0.70f) == InputAction::VideoNext);

    EXPECT_TRUE(mapper.update_left_trigger(0.80f) == InputAction::VideoPrev);
    EXPECT_TRUE(mapper.update_left_trigger(0.90f) == InputAction::None);
    EXPECT_TRUE(mapper.update_left_trigger(0.10f) == InputAction::None);
    EXPECT_TRUE(mapper.update_left_trigger(0.65f) == InputAction::VideoPrev);
}
