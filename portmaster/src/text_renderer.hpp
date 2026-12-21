#pragma once

#include "gl2d_renderer.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace localtv {

struct TextSize {
    int width = 0;
    int height = 0;
};

class TextRenderer {
public:
    TextRenderer() = default;
    ~TextRenderer();

    TextRenderer(const TextRenderer&) = delete;
    TextRenderer& operator=(const TextRenderer&) = delete;

    bool init(Gl2dRenderer* gl, const std::string& explicit_font_path, const std::string& base_dir);
    void shutdown();

    bool ready() const { return ready_; }

    TextSize measure(const std::string& utf8_text, int pixel_size);

    void draw(const std::string& utf8_text,
              float x, float y,
              int pixel_size,
              const Color& color,
              bool with_osd_shadow = false,
              int max_width = 0);

private:
    struct CachedText {
        uint32_t texture_id = 0;
        int width = 0;
        int height = 0;
    };

    const CachedText* get_or_rasterize(const std::string& utf8_text, int pixel_size);
    void clear_cache();

    Gl2dRenderer* gl_ = nullptr;
    void* ft_lib_ = nullptr;
    void* ft_face_ = nullptr;
    bool ready_ = false;
    std::unordered_map<std::string, CachedText> cache_;
};

}  // namespace localtv
