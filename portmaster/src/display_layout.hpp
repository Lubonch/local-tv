#pragma once

#include "config.hpp"

#include <vector>

namespace localtv {

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

enum class ResolvedDisplayMode {
    DualWindow,
    StackedCanvas,
    SingleScreen
};

struct DisplayPlan {
    ResolvedDisplayMode mode = ResolvedDisplayMode::SingleScreen;
    int top_display_index = 0;
    int bottom_display_index = -1;
    Rect top_window_rect;
    Rect bottom_window_rect;
    Rect top_viewport;     // Viewport inside top window
    Rect bottom_viewport;  // Viewport inside bottom window (or bottom half in StackedCanvas)

    bool is_dual_screen() const {
        return mode == ResolvedDisplayMode::DualWindow ||
               mode == ResolvedDisplayMode::StackedCanvas;
    }
};

// Pure planner that determines display strategy and screen coordinates given detected SDL displays.
DisplayPlan compute_display_plan(const std::vector<Rect>& detected_displays,
                                 DisplayMode requested_mode,
                                 bool swap_screens,
                                 int explicit_top_index = -1,
                                 int explicit_bottom_index = -1);

// Computes fallback single-screen plan if secondary display creation fails at runtime.
DisplayPlan fallback_single_screen_plan(const std::vector<Rect>& detected_displays,
                                        int preferred_index = 0);

// Pure grid hit-test helper for bottom-screen / OSD touch selection.
// Returns channel index [0, total_channels) or -1 if outside list area.
int grid_hit_test(int local_y,
                  int list_top_y,
                  int list_height,
                  int row_height,
                  int scroll_offset_px,
                  int total_channels);

// Keeps focused row visible within list viewport; returns clamped scroll offset in pixels.
int compute_grid_scroll_offset(int focused_index,
                               int current_scroll_px,
                               int list_height,
                               int row_height,
                               int total_channels);

}  // namespace localtv
