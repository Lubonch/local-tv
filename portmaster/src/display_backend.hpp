#pragma once

#include "config.hpp"
#include "display_layout.hpp"

#include <SDL.h>
#include <cstdint>

namespace localtv {

class DisplayBackend {
public:
    DisplayBackend() = default;
    ~DisplayBackend();

    DisplayBackend(const DisplayBackend&) = delete;
    DisplayBackend& operator=(const DisplayBackend&) = delete;

    bool init(const AppConfig& config);
    void shutdown();

    const DisplayPlan& plan() const { return plan_; }
    bool is_gles() const { return is_gles_; }
    bool is_dual_screen() const { return plan_.is_dual_screen(); }

    SDL_Window* top_window() const { return top_window_; }
    SDL_Window* bottom_window() const { return bottom_window_; }
    uint32_t top_window_id() const;
    uint32_t bottom_window_id() const;

    // Gets current drawable dimensions for top & bottom viewports.
    Rect current_top_viewport() const;
    Rect current_bottom_viewport() const;
    int top_surface_height() const;
    int bottom_surface_height() const;

    bool make_top_current();
    bool make_bottom_current();
    void swap_top();
    void swap_bottom();

    // Offscreen FBO for video rendering in StackedCanvas mode so mpv only fills the top viewport.
    bool ensure_video_fbo(int width, int height);
    uint32_t video_fbo() const { return video_fbo_; }
    uint32_t video_fbo_texture() const { return video_fbo_tex_; }

private:
    bool create_gl_context_for_window(SDL_Window* win);
    void destroy_video_fbo();

    DisplayPlan plan_;
    SDL_Window* top_window_ = nullptr;
    SDL_Window* bottom_window_ = nullptr;
    SDL_GLContext gl_context_ = nullptr;
    bool is_gles_ = true;

    uint32_t video_fbo_ = 0;
    uint32_t video_fbo_tex_ = 0;
    int video_fbo_w_ = 0;
    int video_fbo_h_ = 0;
};

}  // namespace localtv
