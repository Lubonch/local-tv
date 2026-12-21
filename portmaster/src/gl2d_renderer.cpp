#include "gl2d_renderer.hpp"

#include <SDL.h>
#include <cstdio>

#if defined(LOCALTV_HAS_GLES2)
#include <GLES2/gl2.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#endif

namespace localtv {
namespace {

struct GlFns {
    bool loaded = false;
    PFNGLCREATESHADERPROC CreateShader = nullptr;
    PFNGLSHADERSOURCEPROC ShaderSource = nullptr;
    PFNGLCOMPILESHADERPROC CompileShader = nullptr;
    PFNGLGETSHADERIVPROC GetShaderiv = nullptr;
    PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog = nullptr;
    PFNGLDELETESHADERPROC DeleteShader = nullptr;
    PFNGLCREATEPROGRAMPROC CreateProgram = nullptr;
    PFNGLATTACHSHADERPROC AttachShader = nullptr;
    PFNGLLINKPROGRAMPROC LinkProgram = nullptr;
    PFNGLGETPROGRAMIVPROC GetProgramiv = nullptr;
    PFNGLGETPROGRAMINFOLOGPROC GetProgramInfoLog = nullptr;
    PFNGLUSEPROGRAMPROC UseProgram = nullptr;
    PFNGLDELETEPROGRAMPROC DeleteProgram = nullptr;
    PFNGLGETATTRIBLOCATIONPROC GetAttribLocation = nullptr;
    PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation = nullptr;
    PFNGLUNIFORM2FPROC Uniform2f = nullptr;
    PFNGLUNIFORM4FPROC Uniform4f = nullptr;
    PFNGLUNIFORM1IPROC Uniform1i = nullptr;
    PFNGLGENBUFFERSPROC GenBuffers = nullptr;
    PFNGLBINDBUFFERPROC BindBuffer = nullptr;
    PFNGLBUFFERDATAPROC BufferData = nullptr;
    PFNGLDELETEBUFFERSPROC DeleteBuffers = nullptr;
    PFNGLENABLEVERTEXATTRIBARRAYPROC EnableVertexAttribArray = nullptr;
    PFNGLDISABLEVERTEXATTRIBARRAYPROC DisableVertexAttribArray = nullptr;
    PFNGLVERTEXATTRIBPOINTERPROC VertexAttribPointer = nullptr;
    PFNGLACTIVETEXTUREPROC ActiveTexture = nullptr;
};

GlFns g_gl;

template <typename Fn>
bool load_fn(Fn& out, const char* name) {
    out = reinterpret_cast<Fn>(SDL_GL_GetProcAddress(name));
    return out != nullptr;
}

bool ensure_gl_loaded() {
    if (g_gl.loaded) return true;
    bool ok = true;
    ok &= load_fn(g_gl.CreateShader, "glCreateShader");
    ok &= load_fn(g_gl.ShaderSource, "glShaderSource");
    ok &= load_fn(g_gl.CompileShader, "glCompileShader");
    ok &= load_fn(g_gl.GetShaderiv, "glGetShaderiv");
    ok &= load_fn(g_gl.GetShaderInfoLog, "glGetShaderInfoLog");
    ok &= load_fn(g_gl.DeleteShader, "glDeleteShader");
    ok &= load_fn(g_gl.CreateProgram, "glCreateProgram");
    ok &= load_fn(g_gl.AttachShader, "glAttachShader");
    ok &= load_fn(g_gl.LinkProgram, "glLinkProgram");
    ok &= load_fn(g_gl.GetProgramiv, "glGetProgramiv");
    ok &= load_fn(g_gl.GetProgramInfoLog, "glGetProgramInfoLog");
    ok &= load_fn(g_gl.UseProgram, "glUseProgram");
    ok &= load_fn(g_gl.DeleteProgram, "glDeleteProgram");
    ok &= load_fn(g_gl.GetAttribLocation, "glGetAttribLocation");
    ok &= load_fn(g_gl.GetUniformLocation, "glGetUniformLocation");
    ok &= load_fn(g_gl.Uniform2f, "glUniform2f");
    ok &= load_fn(g_gl.Uniform4f, "glUniform4f");
    ok &= load_fn(g_gl.Uniform1i, "glUniform1i");
    ok &= load_fn(g_gl.GenBuffers, "glGenBuffers");
    ok &= load_fn(g_gl.BindBuffer, "glBindBuffer");
    ok &= load_fn(g_gl.BufferData, "glBufferData");
    ok &= load_fn(g_gl.DeleteBuffers, "glDeleteBuffers");
    ok &= load_fn(g_gl.EnableVertexAttribArray, "glEnableVertexAttribArray");
    ok &= load_fn(g_gl.DisableVertexAttribArray, "glDisableVertexAttribArray");
    ok &= load_fn(g_gl.VertexAttribPointer, "glVertexAttribPointer");
    ok &= load_fn(g_gl.ActiveTexture, "glActiveTexture");
    g_gl.loaded = ok;
    return ok;
}

GLuint compile_shader(GLenum type, const char* src) {
    GLuint s = g_gl.CreateShader(type);
    g_gl.ShaderSource(s, 1, &src, nullptr);
    g_gl.CompileShader(s);
    GLint status = 0;
    g_gl.GetShaderiv(s, GL_COMPILE_STATUS, &status);
    if (!status) {
        char log[512];
        g_gl.GetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[gl2d] Shader compile error: %s\n", log);
        g_gl.DeleteShader(s);
        return 0;
    }
    return s;
}

}  // namespace

Gl2dRenderer::~Gl2dRenderer() {
    shutdown();
}

bool Gl2dRenderer::init(bool is_gles) {
    if (initialized_) return true;
    if (!ensure_gl_loaded()) {
        std::fprintf(stderr, "[gl2d] Failed to resolve OpenGL shader functions\n");
        return false;
    }

    const char* vs_src = is_gles
        ? R"(
            #version 100
            attribute vec2 a_pos;
            attribute vec2 a_uv;
            uniform vec2 u_screen;
            varying vec2 v_uv;
            void main() {
                vec2 ndc = vec2(
                    (a_pos.x / u_screen.x) * 2.0 - 1.0,
                    1.0 - (a_pos.y / u_screen.y) * 2.0
                );
                gl_Position = vec4(ndc, 0.0, 1.0);
                v_uv = a_uv;
            }
          )"
        : R"(
            #version 120
            attribute vec2 a_pos;
            attribute vec2 a_uv;
            uniform vec2 u_screen;
            varying vec2 v_uv;
            void main() {
                vec2 ndc = vec2(
                    (a_pos.x / u_screen.x) * 2.0 - 1.0,
                    1.0 - (a_pos.y / u_screen.y) * 2.0
                );
                gl_Position = vec4(ndc, 0.0, 1.0);
                v_uv = a_uv;
            }
          )";

    const char* fs_src = is_gles
        ? R"(
            #version 100
            precision mediump float;
            varying vec2 v_uv;
            uniform sampler2D u_tex;
            uniform vec4 u_color;
            void main() {
                gl_FragColor = texture2D(u_tex, v_uv) * u_color;
            }
          )"
        : R"(
            #version 120
            varying vec2 v_uv;
            uniform sampler2D u_tex;
            uniform vec4 u_color;
            void main() {
                gl_FragColor = texture2D(u_tex, v_uv) * u_color;
            }
          )";

    GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);
    if (!vs || !fs) {
        if (vs) g_gl.DeleteShader(vs);
        if (fs) g_gl.DeleteShader(fs);
        return false;
    }

    GLuint prog = g_gl.CreateProgram();
    g_gl.AttachShader(prog, vs);
    g_gl.AttachShader(prog, fs);
    g_gl.LinkProgram(prog);
    g_gl.DeleteShader(vs);
    g_gl.DeleteShader(fs);

    GLint linked = 0;
    g_gl.GetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[512];
        g_gl.GetProgramInfoLog(prog, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[gl2d] Program link error: %s\n", log);
        g_gl.DeleteProgram(prog);
        return false;
    }

    program_ = prog;
    loc_pos_ = g_gl.GetAttribLocation(prog, "a_pos");
    loc_uv_ = g_gl.GetAttribLocation(prog, "a_uv");
    loc_screen_ = g_gl.GetUniformLocation(prog, "u_screen");
    loc_color_ = g_gl.GetUniformLocation(prog, "u_color");
    loc_tex_ = g_gl.GetUniformLocation(prog, "u_tex");

    GLuint vbo = 0;
    g_gl.GenBuffers(1, &vbo);
    vbo_ = vbo;

    const uint8_t white[4] = {255, 255, 255, 255};
    white_tex_ = create_rgba_texture(1, 1, white);

    initialized_ = true;
    return true;
}

void Gl2dRenderer::shutdown() {
    if (!initialized_) return;
    if (white_tex_) {
        destroy_texture(white_tex_);
        white_tex_ = 0;
    }
    if (vbo_) {
        GLuint id = vbo_;
        g_gl.DeleteBuffers(1, &id);
        vbo_ = 0;
    }
    if (program_) {
        g_gl.DeleteProgram(program_);
        program_ = 0;
    }
    initialized_ = false;
}

void Gl2dRenderer::begin_viewport(int vp_x, int vp_y, int vp_w, int vp_h, int surface_h) {
    vp_x_ = vp_x;
    vp_y_ = vp_y;
    vp_w_ = vp_w > 0 ? vp_w : 1;
    vp_h_ = vp_h > 0 ? vp_h : 1;
    surface_h_ = surface_h > 0 ? surface_h : vp_h_;

    // Convert top-left viewport y to OpenGL bottom-left y
    const int gl_y = surface_h_ - (vp_y_ + vp_h_);
    glViewport(vp_x_, gl_y, vp_w_, vp_h_);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Gl2dRenderer::clear(const Color& c) {
    glClearColor(c.r, c.g, c.b, c.a);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Gl2dRenderer::set_clip(int local_x, int local_y, int w, int h) {
    const int abs_x = vp_x_ + local_x;
    const int abs_y = vp_y_ + local_y;
    const int gl_y = surface_h_ - (abs_y + h);
    glEnable(GL_SCISSOR_TEST);
    glScissor(abs_x, gl_y, w > 0 ? w : 0, h > 0 ? h : 0);
}

void Gl2dRenderer::clear_clip() {
    glDisable(GL_SCISSOR_TEST);
}

void Gl2dRenderer::draw_rect(float x, float y, float w, float h, const Color& c) {
    draw_texture(white_tex_, x, y, w, h, c);
}

void Gl2dRenderer::draw_texture(uint32_t texture_id,
                                float x, float y, float w, float h,
                                const Color& tint) {
    if (!initialized_ || texture_id == 0 || w <= 0.0f || h <= 0.0f) return;

    const float verts[24] = {
        x,     y,     0.0f, 0.0f,
        x + w, y,     1.0f, 0.0f,
        x,     y + h, 0.0f, 1.0f,

        x + w, y,     1.0f, 0.0f,
        x + w, y + h, 1.0f, 1.0f,
        x,     y + h, 0.0f, 1.0f
    };

    g_gl.UseProgram(program_);
    g_gl.Uniform2f(loc_screen_, static_cast<float>(vp_w_), static_cast<float>(vp_h_));
    g_gl.Uniform4f(loc_color_, tint.r, tint.g, tint.b, tint.a);
    g_gl.ActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_id);
    g_gl.Uniform1i(loc_tex_, 0);

    g_gl.BindBuffer(GL_ARRAY_BUFFER, vbo_);
    g_gl.BufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STREAM_DRAW);

    g_gl.EnableVertexAttribArray(static_cast<GLuint>(loc_pos_));
    g_gl.EnableVertexAttribArray(static_cast<GLuint>(loc_uv_));
    g_gl.VertexAttribPointer(static_cast<GLuint>(loc_pos_), 2, GL_FLOAT, GL_FALSE,
                             4 * sizeof(float), reinterpret_cast<const void*>(0));
    g_gl.VertexAttribPointer(static_cast<GLuint>(loc_uv_), 2, GL_FLOAT, GL_FALSE,
                             4 * sizeof(float), reinterpret_cast<const void*>(2 * sizeof(float)));

    glDrawArrays(GL_TRIANGLES, 0, 6);

    g_gl.DisableVertexAttribArray(static_cast<GLuint>(loc_pos_));
    g_gl.DisableVertexAttribArray(static_cast<GLuint>(loc_uv_));
    g_gl.BindBuffer(GL_ARRAY_BUFFER, 0);
}

uint32_t Gl2dRenderer::create_rgba_texture(int w, int h, const uint8_t* rgba_pixels) {
    if (w <= 0 || h <= 0 || !rgba_pixels) return 0;
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba_pixels);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

void Gl2dRenderer::destroy_texture(uint32_t texture_id) {
    if (!texture_id) return;
    GLuint id = texture_id;
    glDeleteTextures(1, &id);
}

}  // namespace localtv
