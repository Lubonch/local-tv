#include "display_layout.hpp"

#include <algorithm>

namespace localtv {
namespace {

Rect safe_display_rect(const std::vector<Rect>& displays, int idx) {
    if (displays.empty()) {
        return Rect{0, 0, 640, 480};
    }
    if (idx < 0 || static_cast<size_t>(idx) >= displays.size()) {
        return displays[0];
    }
    Rect r = displays[static_cast<size_t>(idx)];
    if (r.w <= 0) r.w = 640;
    if (r.h <= 0) r.h = 480;
    return r;
}

bool looks_like_stacked_dual_canvas(const Rect& r) {
    if (r.w <= 0 || r.h <= 0) return false;
    // Dual vertically stacked panels (e.g., 640x960, 720x1440) have height significantly > width
    return static_cast<double>(r.h) >= static_cast<double>(r.w) * 1.45;
}

}  // namespace

DisplayPlan fallback_single_screen_plan(const std::vector<Rect>& detected_displays,
                                        int preferred_index) {
    DisplayPlan plan;
    plan.mode = ResolvedDisplayMode::SingleScreen;
    const int idx = (preferred_index >= 0 &&
                     static_cast<size_t>(preferred_index) < detected_displays.size())
                        ? preferred_index
                        : 0;
    Rect r = safe_display_rect(detected_displays, idx);
    plan.top_display_index = idx;
    plan.bottom_display_index = -1;
    plan.top_window_rect = r;
    plan.top_viewport = Rect{0, 0, r.w, r.h};
    plan.bottom_window_rect = Rect{0, 0, 0, 0};
    plan.bottom_viewport = Rect{0, 0, 0, 0};
    return plan;
}

DisplayPlan compute_display_plan(const std::vector<Rect>& detected_displays,
                                 DisplayMode requested_mode,
                                 bool swap_screens,
                                 int explicit_top_index,
                                 int explicit_bottom_index) {
    if (detected_displays.empty()) {
        return fallback_single_screen_plan(detected_displays, 0);
    }

    if (requested_mode == DisplayMode::Single) {
        int idx = (explicit_top_index >= 0 &&
                   static_cast<size_t>(explicit_top_index) < detected_displays.size())
                      ? explicit_top_index
                      : 0;
        return fallback_single_screen_plan(detected_displays, idx);
    }

    const bool has_multi_displays = detected_displays.size() >= 2;
    const bool use_dual_window =
        (requested_mode == DisplayMode::Dual && has_multi_displays) ||
        (requested_mode == DisplayMode::Auto && has_multi_displays);

    if (use_dual_window) {
        int top_idx = 0;
        int bottom_idx = 1;

        if (explicit_top_index >= 0 &&
            explicit_bottom_index >= 0 &&
            explicit_top_index != explicit_bottom_index &&
            static_cast<size_t>(explicit_top_index) < detected_displays.size() &&
            static_cast<size_t>(explicit_bottom_index) < detected_displays.size()) {
            top_idx = explicit_top_index;
            bottom_idx = explicit_bottom_index;
        } else {
            // Auto-order vertically stacked outputs: smaller Y is physically on top
            const Rect& d0 = detected_displays[0];
            const Rect& d1 = detected_displays[1];
            if (d1.y < d0.y) {
                top_idx = 1;
                bottom_idx = 0;
            }
        }

        if (swap_screens) {
            std::swap(top_idx, bottom_idx);
        }

        Rect top_r = safe_display_rect(detected_displays, top_idx);
        Rect bot_r = safe_display_rect(detected_displays, bottom_idx);

        DisplayPlan plan;
        plan.mode = ResolvedDisplayMode::DualWindow;
        plan.top_display_index = top_idx;
        plan.bottom_display_index = bottom_idx;
        plan.top_window_rect = top_r;
        plan.bottom_window_rect = bot_r;
        plan.top_viewport = Rect{0, 0, top_r.w, top_r.h};
        plan.bottom_viewport = Rect{0, 0, bot_r.w, bot_r.h};
        return plan;
    }

    const Rect primary = safe_display_rect(detected_displays, 0);
    const bool use_stacked =
        (requested_mode == DisplayMode::Stacked) ||
        (requested_mode == DisplayMode::Auto && looks_like_stacked_dual_canvas(primary));

    if (use_stacked) {
        DisplayPlan plan;
        plan.mode = ResolvedDisplayMode::StackedCanvas;
        plan.top_display_index = 0;
        plan.bottom_display_index = 0;
        plan.top_window_rect = primary;
        plan.bottom_window_rect = primary;

        const int half_h = primary.h / 2;
        const Rect upper{0, 0, primary.w, half_h};
        const Rect lower{0, half_h, primary.w, primary.h - half_h};
        if (swap_screens) {
            plan.top_viewport = lower;
            plan.bottom_viewport = upper;
        } else {
            plan.top_viewport = upper;
            plan.bottom_viewport = lower;
        }
        return plan;
    }

    return fallback_single_screen_plan(detected_displays, 0);
}

int grid_hit_test(int local_y,
                  int list_top_y,
                  int list_height,
                  int row_height,
                  int scroll_offset_px,
                  int total_channels) {
    if (total_channels <= 0 || row_height <= 0 || list_height <= 0) {
        return -1;
    }
    if (local_y < list_top_y || local_y >= list_top_y + list_height) {
        return -1;
    }
    const int content_y = (local_y - list_top_y) + std::max(0, scroll_offset_px);
    const int idx = content_y / row_height;
    if (idx < 0 || idx >= total_channels) {
        return -1;
    }
    return idx;
}

int compute_grid_scroll_offset(int focused_index,
                               int current_scroll_px,
                               int list_height,
                               int row_height,
                               int total_channels) {
    if (total_channels <= 0 || row_height <= 0 || list_height <= 0) {
        return 0;
    }
    const int total_height = total_channels * row_height;
    const int max_scroll = std::max(0, total_height - list_height);
    int scroll = std::clamp(current_scroll_px, 0, max_scroll);

    if (focused_index >= 0 && focused_index < total_channels) {
        const int row_top = focused_index * row_height;
        const int row_bottom = row_top + row_height;
        if (row_top < scroll) {
            scroll = row_top;
        } else if (row_bottom > scroll + list_height) {
            scroll = row_bottom - list_height;
        }
    }
    return std::clamp(scroll, 0, max_scroll);
}

}  // namespace localtv
