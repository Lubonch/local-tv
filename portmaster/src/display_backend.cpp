#include "display_backend.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>

#if defined(LOCALTV_HAS_GLES2)
#include <GLES2/gl2.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#endif

namespace localtv {
namespace {

struct FboFns {
    bool loaded = false;
    PFNGLGENFRAMEBUFFERSPROC GenFramebuffers = nullptr;
    PFNGLBINDFRAMEBUFFERPROC BindFramebuffer = nullptr;
    PFNGLFRAMEBUFFERTEXTURE2DPROC FramebufferTexture2D = nullptr;
    PFNGLCHECKFRAMEBUFFERSTATUSPROC CheckFramebufferStatus = nullptr;
    PFNGLDELETEFRAMEBUFFERSPROC DeleteFramebuffers = nullptr;
};

FboFns g_fbo;

bool ensure_fbo_fns() {
    if (g_fbo.loaded) return true;
    g_fbo.GenFramebuffers = reinterpret_cast<PFNGLGENFRAMEBUFFERSPROC>(SDL_GL_GetProcAddress("glGenFramebuffers"));
    g_fbo.BindFramebuffer = reinterpret_cast<PFNGLBINDFRAMEBUFFERPROC>(SDL_GL_GetProcAddress("glBindFramebuffer"));
    g_fbo.FramebufferTexture2D = reinterpret_cast<PFNGLFRAMEBUFFERTEXTURE2DPROC>(SDL_GL_GetProcAddress("glFramebufferTexture2D"));
    g_fbo.CheckFramebufferStatus = reinterpret_cast<PFNGLCHECKFRAMEBUFFERSTATUSPROC>(SDL_GL_GetProcAddress("glCheckFramebufferStatus"));
    g_fbo.DeleteFramebuffers = reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(SDL_GL_GetProcAddress("glDeleteFramebuffers"));
    g_fbo.loaded = g_fbo.GenFramebuffers && g_fbo.BindFramebuffer &&
                   g_fbo.FramebufferTexture2D && g_fbo.CheckFramebufferStatus &&
                   g_fbo.DeleteFramebuffers;
    return g_fbo.loaded;
}

}  // namespace

DisplayBackend::~DisplayBackend() {
    shutdown();
}

bool DisplayBackend::create_gl_context_for_window(SDL_Window* win) {
    // Prefer OpenGL ES 2.0 (native on ARM64 handhelds like RG DS / Mali / Panfrost)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    gl_context_ = SDL_GL_CreateContext(win);
    if (gl_context_) {
        is_gles_ = true;
        return true;
    }

    // Fallback to desktop OpenGL 2.1 for dev machines without EGL/GLES2
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    gl_context_ = SDL_GL_CreateContext(win);
    if (gl_context_) {
        is_gles_ = false;
        return true;
    }

    std::fprintf(stderr, "[display] SDL_GL_CreateContext failed: %s\n", SDL_GetError());
    return false;
}

bool DisplayBackend::init(const AppConfig& config) {
    const char* video_driver = SDL_GetCurrentVideoDriver();
    const int num_displays = SDL_GetNumVideoDisplays();
    std::fprintf(stderr, "[display] SDL driver='%s' displays=%d\n",
                 video_driver ? video_driver : "unknown", num_displays);
    std::vector<Rect> displays;
    for (int i = 0; i < num_displays; ++i) {
        SDL_Rect b{};
        if (SDL_GetDisplayBounds(i, &b) == 0) {
            displays.push_back(Rect{b.x, b.y, b.w, b.h});
            std::fprintf(stderr, "[display]   #%d bounds=%d,%d %dx%d\n",
                         i, b.x, b.y, b.w, b.h);
        }
    }

    plan_ = compute_display_plan(displays,
                                 config.display_mode,
                                 config.swap_screens,
                                 config.top_display_index,
                                 config.bottom_display_index);

    const bool dev_windowed = (std::getenv("LOCALTV_WINDOWED") != nullptr);
    Uint32 base_flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
    if (dev_windowed) {
        base_flags |= SDL_WINDOW_RESIZABLE;
    } else {
        // Borderless plays cleanly with Wayland/Sway tiling on ROCKNIX & fullscreen on KMSDRM
        base_flags |= SDL_WINDOW_BORDERLESS;
    }

    const Rect top_r = plan_.top_window_rect;
    int win_w = dev_windowed ? std::min(top_r.w, 1280) : top_r.w;
    int win_h = dev_windowed ? std::min(top_r.h, 720) : top_r.h;
    int win_x = dev_windowed ? SDL_WINDOWPOS_CENTERED : top_r.x;
    int win_y = dev_windowed ? SDL_WINDOWPOS_CENTERED : top_r.y;

    top_window_ = SDL_CreateWindow("Local TV", win_x, win_y, win_w, win_h, base_flags);
    if (!top_window_) {
        std::fprintf(stderr, "[display] Failed to create primary window: %s\n", SDL_GetError());
        return false;
    }

    if (!create_gl_context_for_window(top_window_)) {
        SDL_DestroyWindow(top_window_);
        top_window_ = nullptr;
        return false;
    }
    SDL_GL_SetSwapInterval(1);

    if (plan_.mode == ResolvedDisplayMode::DualWindow) {
        const Rect bot_r = plan_.bottom_window_rect;
        bottom_window_ = SDL_CreateWindow("Local TV - Grilla",
                                          bot_r.x, bot_r.y, bot_r.w, bot_r.h,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_BORDERLESS | SDL_WINDOW_SHOWN);
        if (!bottom_window_ || SDL_GL_MakeCurrent(bottom_window_, gl_context_) != 0) {
            std::fprintf(stderr,
                         "[display] Secondary display init failed (%s); falling back to single-screen OSD\n",
                         SDL_GetError());
            if (bottom_window_) {
                SDL_DestroyWindow(bottom_window_);
                bottom_window_ = nullptr;
            }
            plan_ = fallback_single_screen_plan(displays, plan_.top_display_index);
        }
        SDL_GL_MakeCurrent(top_window_, gl_context_);
    }

    const char* gl_vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const char* gl_renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    int top_dw = 0, top_dh = 0;
    SDL_GL_GetDrawableSize(top_window_, &top_dw, &top_dh);
    int bot_dw = 0, bot_dh = 0;
    if (bottom_window_) {
        SDL_GL_GetDrawableSize(bottom_window_, &bot_dw, &bot_dh);
    }
    std::fprintf(stderr,
                 "[display] Active mode=%s (displays=%d, gles=%d, top_disp=%d %dx%d, bot_disp=%d %dx%d, gl='%s' / '%s')\n",
                 plan_.mode == ResolvedDisplayMode::DualWindow
                     ? "dual"
                     : (plan_.mode == ResolvedDisplayMode::StackedCanvas ? "stacked" : "single"),
                 num_displays,
                 is_gles_ ? 1 : 0,
                 SDL_GetWindowDisplayIndex(top_window_), top_dw, top_dh,
                 bottom_window_ ? SDL_GetWindowDisplayIndex(bottom_window_) : -1, bot_dw, bot_dh,
                 gl_vendor ? gl_vendor : "?",
                 gl_renderer ? gl_renderer : "?");
    return true;
}

void DisplayBackend::destroy_video_fbo() {
    if (video_fbo_ && g_fbo.loaded) {
        GLuint f = video_fbo_;
        g_fbo.DeleteFramebuffers(1, &f);
        video_fbo_ = 0;
    }
    if (video_fbo_tex_) {
        GLuint t = video_fbo_tex_;
        glDeleteTextures(1, &t);
        video_fbo_tex_ = 0;
    }
    video_fbo_w_ = 0;
    video_fbo_h_ = 0;
}

bool DisplayBackend::ensure_video_fbo(int width, int height) {
    if (width <= 0 || height <= 0) return false;
    if (video_fbo_ && video_fbo_w_ == width && video_fbo_h_ == height) {
        return true;
    }
    if (!ensure_fbo_fns()) return false;

    destroy_video_fbo();

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindTexture(GL_TEXTURE_2D, 0);

    GLuint fbo = 0;
    g_fbo.GenFramebuffers(1, &fbo);
    g_fbo.BindFramebuffer(GL_FRAMEBUFFER, fbo);
    g_fbo.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    const GLenum status = g_fbo.CheckFramebufferStatus(GL_FRAMEBUFFER);
    g_fbo.BindFramebuffer(GL_FRAMEBUFFER, 0);

    if (status != GL_FRAMEBUFFER_COMPLETE) {
        g_fbo.DeleteFramebuffers(1, &fbo);
        glDeleteTextures(1, &tex);
        return false;
    }

    video_fbo_ = fbo;
    video_fbo_tex_ = tex;
    video_fbo_w_ = width;
    video_fbo_h_ = height;
    return true;
}

void DisplayBackend::shutdown() {
    if (top_window_ && gl_context_) {
        SDL_GL_MakeCurrent(top_window_, gl_context_);
        destroy_video_fbo();
    }
    if (gl_context_) {
        SDL_GL_DeleteContext(gl_context_);
        gl_context_ = nullptr;
    }
    if (bottom_window_) {
        SDL_DestroyWindow(bottom_window_);
        bottom_window_ = nullptr;
    }
    if (top_window_) {
        SDL_DestroyWindow(top_window_);
        top_window_ = nullptr;
    }
}

uint32_t DisplayBackend::top_window_id() const {
    return top_window_ ? SDL_GetWindowID(top_window_) : 0;
}

uint32_t DisplayBackend::bottom_window_id() const {
    return bottom_window_ ? SDL_GetWindowID(bottom_window_) : 0;
}

Rect DisplayBackend::current_top_viewport() const {
    if (!top_window_) return plan_.top_viewport;
    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(top_window_, &w, &h);
    if (plan_.mode == ResolvedDisplayMode::StackedCanvas) {
        const int half_h = h / 2;
        if (plan_.top_viewport.y > 0) {
            return Rect{0, half_h, w, h - half_h};
        }
        return Rect{0, 0, w, half_h};
    }
    return Rect{0, 0, w, h};
}

Rect DisplayBackend::current_bottom_viewport() const {
    if (plan_.mode == ResolvedDisplayMode::DualWindow && bottom_window_) {
        int w = 0, h = 0;
        SDL_GL_GetDrawableSize(bottom_window_, &w, &h);
        return Rect{0, 0, w, h};
    }
    if (plan_.mode == ResolvedDisplayMode::StackedCanvas && top_window_) {
        int w = 0, h = 0;
        SDL_GL_GetDrawableSize(top_window_, &w, &h);
        const int half_h = h / 2;
        if (plan_.bottom_viewport.y == 0) {
            return Rect{0, 0, w, half_h};
        }
        return Rect{0, half_h, w, h - half_h};
    }
    return current_top_viewport();
}

int DisplayBackend::top_surface_height() const {
    if (!top_window_) return 480;
    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(top_window_, &w, &h);
    return h;
}

int DisplayBackend::bottom_surface_height() const {
    if (plan_.mode == ResolvedDisplayMode::DualWindow && bottom_window_) {
        int w = 0, h = 0;
        SDL_GL_GetDrawableSize(bottom_window_, &w, &h);
        return h;
    }
    return top_surface_height();
}

bool DisplayBackend::make_top_current() {
    return top_window_ && gl_context_ && SDL_GL_MakeCurrent(top_window_, gl_context_) == 0;
}

bool DisplayBackend::make_bottom_current() {
    if (plan_.mode == ResolvedDisplayMode::DualWindow) {
        return bottom_window_ && gl_context_ && SDL_GL_MakeCurrent(bottom_window_, gl_context_) == 0;
    }
    return make_top_current();
}

void DisplayBackend::swap_top() {
    if (top_window_) SDL_GL_SwapWindow(top_window_);
}

void DisplayBackend::swap_bottom() {
    if (plan_.mode == ResolvedDisplayMode::DualWindow && bottom_window_) {
        SDL_GL_SwapWindow(bottom_window_);
    }
}

}  // namespace localtv
