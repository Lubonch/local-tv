#include "text_renderer.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace localtv {
namespace {

std::vector<uint32_t> decode_utf8(const std::string& s) {
    std::vector<uint32_t> out;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(c);
            ++i;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
            uint32_t cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3F);
            out.push_back(cp);
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
            uint32_t cp = ((c & 0x0F) << 12) |
                          ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6) |
                          (static_cast<unsigned char>(s[i + 2]) & 0x3F);
            out.push_back(cp);
            i += 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < s.size()) {
            uint32_t cp = ((c & 0x07) << 18) |
                          ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 12) |
                          ((static_cast<unsigned char>(s[i + 2]) & 0x3F) << 6) |
                          (static_cast<unsigned char>(s[i + 3]) & 0x3F);
            out.push_back(cp);
            i += 4;
        } else {
            out.push_back('?');
            ++i;
        }
    }
    return out;
}

std::string resolve_font_file(const std::string& explicit_path, const std::string& base_dir) {
    namespace fs = std::filesystem;
    std::vector<std::string> candidates;
    if (!explicit_path.empty()) {
        candidates.push_back(explicit_path);
    }
    if (!base_dir.empty()) {
        candidates.push_back((fs::path(base_dir) / "fonts" / "DejaVuSans-Bold.ttf").string());
        candidates.push_back((fs::path(base_dir) / "fonts" / "LiberationSans-Bold.ttf").string());
    }
    candidates.push_back("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf");
    candidates.push_back("/usr/share/fonts/TTF/DejaVuSans-Bold.ttf");
    candidates.push_back("/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf");
    candidates.push_back("/usr/share/fonts/liberation/LiberationSans-Bold.ttf");
    candidates.push_back("/usr/share/fonts/noto/NotoSans-Bold.ttf");
    candidates.push_back("/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf");
    candidates.push_back("/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf");

    std::error_code ec;
    for (const auto& c : candidates) {
        if (!c.empty() && fs::exists(c, ec) && !ec && fs::is_regular_file(c, ec)) {
            return c;
        }
    }
    return "";
}

}  // namespace

TextRenderer::~TextRenderer() {
    shutdown();
}

bool TextRenderer::init(Gl2dRenderer* gl,
                        const std::string& explicit_font_path,
                        const std::string& base_dir) {
    gl_ = gl;
    const std::string font_file = resolve_font_file(explicit_font_path, base_dir);
    if (font_file.empty()) {
        std::fprintf(stderr, "[text] No TrueType font found; text rendering disabled\n");
        return false;
    }

    FT_Library lib = nullptr;
    if (FT_Init_FreeType(&lib) != 0) {
        std::fprintf(stderr, "[text] FT_Init_FreeType failed\n");
        return false;
    }

    FT_Face face = nullptr;
    if (FT_New_Face(lib, font_file.c_str(), 0, &face) != 0) {
        std::fprintf(stderr, "[text] FT_New_Face failed for %s\n", font_file.c_str());
        FT_Done_FreeType(lib);
        return false;
    }

    ft_lib_ = lib;
    ft_face_ = face;
    ready_ = true;
    return true;
}

void TextRenderer::clear_cache() {
    if (gl_) {
        for (auto& kv : cache_) {
            gl_->destroy_texture(kv.second.texture_id);
        }
    }
    cache_.clear();
}

void TextRenderer::shutdown() {
    clear_cache();
    if (ft_face_) {
        FT_Done_Face(static_cast<FT_Face>(ft_face_));
        ft_face_ = nullptr;
    }
    if (ft_lib_) {
        FT_Done_FreeType(static_cast<FT_Library>(ft_lib_));
        ft_lib_ = nullptr;
    }
    ready_ = false;
}

const TextRenderer::CachedText* TextRenderer::get_or_rasterize(const std::string& utf8_text,
                                                               int pixel_size) {
    if (!ready_ || !gl_ || utf8_text.empty()) return nullptr;
    pixel_size = std::clamp(pixel_size, 8, 96);

    const std::string key = std::to_string(pixel_size) + ":" + utf8_text;
    auto it = cache_.find(key);
    if (it != cache_.end()) {
        return &it->second;
    }

    if (cache_.size() > 256) {
        clear_cache();
    }

    FT_Face face = static_cast<FT_Face>(ft_face_);
    FT_Set_Pixel_Sizes(face, 0, static_cast<FT_UInt>(pixel_size));

    const auto codepoints = decode_utf8(utf8_text);
    struct GlyphBmp {
        int x_offset = 0;
        int top = 0;
        int width = 0;
        int rows = 0;
        std::vector<uint8_t> buf;
    };
    std::vector<GlyphBmp> glyphs;
    glyphs.reserve(codepoints.size());

    int pen_x = 0;
    int max_ascent = 0;
    int max_descent = 0;
    int total_width = 0;

    for (uint32_t cp : codepoints) {
        if (FT_Load_Char(face, cp, FT_LOAD_RENDER) != 0) {
            continue;
        }
        FT_GlyphSlot slot = face->glyph;
        GlyphBmp g;
        g.x_offset = pen_x + slot->bitmap_left;
        g.top = slot->bitmap_top;
        g.width = static_cast<int>(slot->bitmap.width);
        g.rows = static_cast<int>(slot->bitmap.rows);
        if (g.width > 0 && g.rows > 0 && slot->bitmap.buffer) {
            g.buf.resize(static_cast<size_t>(g.width) * static_cast<size_t>(g.rows));
            for (int r = 0; r < g.rows; ++r) {
                const uint8_t* src = slot->bitmap.buffer + r * slot->bitmap.pitch;
                std::copy(src, src + g.width, g.buf.data() + static_cast<size_t>(r) * g.width);
            }
        }
        max_ascent = std::max(max_ascent, g.top);
        max_descent = std::max(max_descent, g.rows - g.top);
        pen_x += static_cast<int>(slot->advance.x >> 6);
        total_width = std::max(total_width, std::max(pen_x, g.x_offset + g.width));
        glyphs.push_back(std::move(g));
    }

    if (total_width <= 0) total_width = 1;
    const int height = std::max(pixel_size, max_ascent + max_descent + 2);
    const int baseline = std::max(max_ascent, pixel_size * 4 / 5);

    std::vector<uint8_t> rgba(static_cast<size_t>(total_width) * static_cast<size_t>(height) * 4u, 0);
    for (const auto& g : glyphs) {
        for (int r = 0; r < g.rows; ++r) {
            const int dst_y = baseline - g.top + r;
            if (dst_y < 0 || dst_y >= height) continue;
            for (int c = 0; c < g.width; ++c) {
                const int dst_x = g.x_offset + c;
                if (dst_x < 0 || dst_x >= total_width) continue;
                const uint8_t a = g.buf[static_cast<size_t>(r) * g.width + static_cast<size_t>(c)];
                const size_t idx = (static_cast<size_t>(dst_y) * total_width + dst_x) * 4u;
                rgba[idx + 0] = 255;
                rgba[idx + 1] = 255;
                rgba[idx + 2] = 255;
                rgba[idx + 3] = std::max(rgba[idx + 3], a);
            }
        }
    }

    CachedText entry;
    entry.texture_id = gl_->create_rgba_texture(total_width, height, rgba.data());
    entry.width = total_width;
    entry.height = height;
    auto [inserted, _] = cache_.emplace(key, entry);
    return &inserted->second;
}

TextSize TextRenderer::measure(const std::string& utf8_text, int pixel_size) {
    const CachedText* ct = get_or_rasterize(utf8_text, pixel_size);
    if (!ct) return TextSize{};
    return TextSize{ct->width, ct->height};
}

void TextRenderer::draw(const std::string& utf8_text,
                        float x, float y,
                        int pixel_size,
                        const Color& color,
                        bool with_osd_shadow,
                        int max_width) {
    if (!ready_ || !gl_ || utf8_text.empty()) return;

    std::string text = utf8_text;
    const CachedText* ct = get_or_rasterize(text, pixel_size);
    if (!ct) return;

    // Truncate with ellipsis if max_width is set and exceeded
    if (max_width > 24 && ct->width > max_width) {
        while (text.size() > 4) {
            // Pop one UTF-8 character from end
            do {
                text.pop_back();
            } while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80);
            ct = get_or_rasterize(text + "…", pixel_size);
            if (!ct || ct->width <= max_width) break;
        }
        if (!ct) return;
    }

    if (with_osd_shadow) {
        const Color shadow{0.0f, 0.0f, 0.0f, 0.85f * color.a};
        static constexpr float kOffsets[8][2] = {
            {-1.0f, -1.0f}, {0.0f, -1.0f}, {1.0f, -1.0f},
            {-1.0f,  0.0f},                {1.0f,  0.0f},
            {-1.0f,  1.0f}, {0.0f,  1.0f}, {1.0f,  1.0f}
        };
        for (const auto& o : kOffsets) {
            gl_->draw_texture(ct->texture_id, x + o[0], y + o[1],
                              static_cast<float>(ct->width), static_cast<float>(ct->height),
                              shadow);
        }
        gl_->draw_texture(ct->texture_id, x, y + 2.0f,
                          static_cast<float>(ct->width), static_cast<float>(ct->height),
                          Color{0.0f, 0.0f, 0.0f, 0.55f * color.a});
    }

    gl_->draw_texture(ct->texture_id, x, y,
                      static_cast<float>(ct->width), static_cast<float>(ct->height),
                      color);
}

}  // namespace localtv
