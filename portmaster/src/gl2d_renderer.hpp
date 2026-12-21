#pragma once

#include <cstdint>

namespace localtv {

struct Color {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    static Color from_rgb8(uint8_t r8, uint8_t g8, uint8_t b8, uint8_t a8 = 255) {
        return Color{r8 / 255.0f, g8 / 255.0f, b8 / 255.0f, a8 / 255.0f};
    }
};

class Gl2dRenderer {
public:
    Gl2dRenderer() = default;
    ~Gl2dRenderer();

    Gl2dRenderer(const Gl2dRenderer&) = delete;
    Gl2dRenderer& operator=(const Gl2dRenderer&) = delete;

    // Must be called with an active SDL OpenGL/GLES2 context.
    bool init(bool is_gles);
    void shutdown();

    void begin_viewport(int vp_x, int vp_y, int vp_w, int vp_h, int surface_h);
    void clear(const Color& c);

    void set_clip(int local_x, int local_y, int w, int h);
    void clear_clip();

    void draw_rect(float x, float y, float w, float h, const Color& c);
    void draw_texture(uint32_t texture_id,
                      float x, float y, float w, float h,
                      const Color& tint = Color{1.0f, 1.0f, 1.0f, 1.0f});

    uint32_t create_rgba_texture(int w, int h, const uint8_t* rgba_pixels);
    void destroy_texture(uint32_t texture_id);

private:
    bool initialized_ = false;
    uint32_t program_ = 0;
    uint32_t white_tex_ = 0;
    uint32_t vbo_ = 0;

    int loc_pos_ = -1;
    int loc_uv_ = -1;
    int loc_screen_ = -1;
    int loc_color_ = -1;
    int loc_tex_ = -1;

    int vp_x_ = 0;
    int vp_y_ = 0;
    int vp_w_ = 640;
    int vp_h_ = 480;
    int surface_h_ = 480;
};

}  // namespace localtv
