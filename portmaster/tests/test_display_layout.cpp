#include "display_layout.hpp"
#include "test_framework.hpp"

using namespace localtv;

TEST_CASE(display_plan_auto_detects_dual_and_orders_by_y) {
    // Inverted DSI order: display 0 is bottom (y=480), display 1 is top (y=0)
    std::vector<Rect> displays = {
        Rect{0, 480, 640, 480},
        Rect{0, 0, 640, 480}
    };

    DisplayPlan plan = compute_display_plan(displays, DisplayMode::Auto, false);
    EXPECT_TRUE(plan.mode == ResolvedDisplayMode::DualWindow);
    EXPECT_TRUE(plan.is_dual_screen());
    EXPECT_EQ(plan.top_display_index, 1);
    EXPECT_EQ(plan.bottom_display_index, 0);

    // swap_screens flips them
    DisplayPlan swapped = compute_display_plan(displays, DisplayMode::Auto, true);
    EXPECT_EQ(swapped.top_display_index, 0);
    EXPECT_EQ(swapped.bottom_display_index, 1);
}

TEST_CASE(display_plan_detects_stacked_canvas_and_swap) {
    // RG DS unified vertical canvas (640x960)
    std::vector<Rect> displays = {Rect{0, 0, 640, 960}};
    DisplayPlan plan = compute_display_plan(displays, DisplayMode::Auto, false);
    EXPECT_TRUE(plan.mode == ResolvedDisplayMode::StackedCanvas);
    EXPECT_EQ(plan.top_viewport.y, 0);
    EXPECT_EQ(plan.top_viewport.h, 480);
    EXPECT_EQ(plan.bottom_viewport.y, 480);
    EXPECT_EQ(plan.bottom_viewport.h, 480);

    DisplayPlan swapped = compute_display_plan(displays, DisplayMode::Stacked, true);
    EXPECT_EQ(swapped.top_viewport.y, 480);
    EXPECT_EQ(swapped.bottom_viewport.y, 0);
}

TEST_CASE(display_plan_single_screen_and_fallback) {
    std::vector<Rect> single = {Rect{0, 0, 1280, 720}};
    DisplayPlan plan = compute_display_plan(single, DisplayMode::Auto, false);
    EXPECT_TRUE(plan.mode == ResolvedDisplayMode::SingleScreen);
    EXPECT_FALSE(plan.is_dual_screen());

    // Requesting Dual on single-screen device falls back safely to SingleScreen
    DisplayPlan forced_dual = compute_display_plan(single, DisplayMode::Dual, false);
    EXPECT_TRUE(forced_dual.mode == ResolvedDisplayMode::SingleScreen);

    // Explicit fallback when secondary init fails
    std::vector<Rect> dual = {Rect{0, 0, 640, 480}, Rect{0, 480, 640, 480}};
    DisplayPlan fb = fallback_single_screen_plan(dual, 0);
    EXPECT_TRUE(fb.mode == ResolvedDisplayMode::SingleScreen);
    EXPECT_EQ(fb.top_window_rect.w, 640);
}

TEST_CASE(grid_hit_test_and_scroll_clamping) {
    EXPECT_EQ(grid_hit_test(60, 56, 300, 50, 0, 10), 0);
    EXPECT_EQ(grid_hit_test(110, 56, 300, 50, 0, 10), 1);
    EXPECT_EQ(grid_hit_test(110, 56, 300, 50, 100, 10), 3);
    EXPECT_EQ(grid_hit_test(20, 56, 300, 50, 0, 10), -1);  // Above list

    int scroll = compute_grid_scroll_offset(8, 0, 200, 50, 10);
    EXPECT_EQ(scroll, 250);  // Row 8 bottom = 450 -> 450 - 200 = 250
}
