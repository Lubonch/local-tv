#include "ui_renderer.hpp"
#include "png_loader.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace localtv {
namespace {

std::string format_local_time_hhmm() {
    const std::time_t now = std::time(nullptr);
    std::tm tm_local{};
    localtime_r(&now, &tm_local);
    std::ostringstream oss;
    oss << std::setw(2) << std::setfill('0') << tm_local.tm_hour
        << ':'
        << std::setw(2) << std::setfill('0') << tm_local.tm_min;
    return oss.str();
}

}  // namespace

UiRenderer::~UiRenderer() {
    shutdown();
}

void UiRenderer::init(Gl2dRenderer* gl, TextRenderer* text) {
    gl_ = gl;
    text_ = text;
}

void UiRenderer::shutdown() {
    if (gl_) {
        for (auto& kv : logo_cache_) {
            if (kv.second.texture_id) {
                gl_->destroy_texture(kv.second.texture_id);
            }
        }
    }
    logo_cache_.clear();
}

const UiRenderer::LogoTexture* UiRenderer::get_local_logo(const std::string& path) {
    if (path.empty() || !gl_) return nullptr;
    auto it = logo_cache_.find(path);
    if (it != logo_cache_.end()) {
        return it->second.texture_id ? &it->second : nullptr;
    }

    LogoTexture entry;
    entry.attempted = true;
    if (auto img = load_png_rgba(path)) {
        entry.texture_id = gl_->create_rgba_texture(img->width, img->height, img->pixels.data());
        entry.width = img->width;
        entry.height = img->height;
    }
    auto [inserted, _] = logo_cache_.emplace(path, entry);
    return inserted->second.texture_id ? &inserted->second : nullptr;
}

void UiRenderer::render_hud(const Rect& viewport, int surface_h, const HudRenderState& state) {
    if (!gl_ || !text_) return;

    gl_->begin_viewport(viewport.x, viewport.y, viewport.w, viewport.h, surface_h);

    const int w = viewport.w;
    const int h = viewport.h;
    const float scale = std::clamp(static_cast<float>(h) / 480.0f, 0.75f, 2.0f);
    const float pad_x = std::round(18.0f * scale);
    const float pad_y = std::round(16.0f * scale);

    // Local TV palette tokens (aligned with src/styles.css)
    const Color c_white = Color::from_rgb8(255, 255, 255, 255);
    const Color c_muted = Color::from_rgb8(255, 255, 255, 180);
    const Color c_onair = Color::from_rgb8(225, 29, 46, 255);   // #e11d2e
    const Color c_danger = Color::from_rgb8(255, 92, 92, 255);  // #ff5c5c
    const Color c_accent = Color::from_rgb8(47, 111, 237, 255); // #2f6fed

    // 1. Center states: NO SIGNAL or TUNING
    if (state.playback_state == PlaybackState::NoSignal) {
        gl_->draw_rect(0, 0, static_cast<float>(w), static_cast<float>(h),
                       Color::from_rgb8(0, 0, 0, 235));
        const int title_sz = static_cast<int>(std::round(24.0f * scale));
        const int detail_sz = static_cast<int>(std::round(14.0f * scale));
        const std::string title = "SIN SEÑAL";
        const TextSize ts = text_->measure(title, title_sz);
        const float cx = (w - ts.width) * 0.5f;
        const float cy = h * 0.44f - ts.height * 0.5f;
        const float dot = std::round(8.0f * scale);
        gl_->draw_rect(cx - dot - 10.0f * scale, cy + (ts.height - dot) * 0.5f, dot, dot, c_danger);
        text_->draw(title, cx, cy, title_sz, c_white, true);

        const std::string detail = state.status_detail.empty()
            ? ("Agregá carpetas de video o archivos .m3u en: " + state.channels_dir)
            : state.status_detail;
        const TextSize ds = text_->measure(detail, detail_sz);
        const float dx = std::max(pad_x, (w - std::min(ds.width, w - static_cast<int>(2 * pad_x))) * 0.5f);
        text_->draw(detail, dx, cy + ts.height + 14.0f * scale, detail_sz, c_muted, false,
                    w - static_cast<int>(2 * pad_x));
    } else if (state.playback_state == PlaybackState::Tuning) {
        const int sz = static_cast<int>(std::round(15.0f * scale));
        const std::string msg = "SINTONIZANDO…";
        const TextSize ts = text_->measure(msg, sz);
        text_->draw(msg, (w - ts.width) * 0.5f, (h - ts.height) * 0.5f, sz, c_white, true);
    } else if (state.playback_state == PlaybackState::Paused) {
        const int sz = static_cast<int>(std::round(15.0f * scale));
        const std::string msg = "PAUSA";
        const TextSize ts = text_->measure(msg, sz);
        text_->draw(msg, (w - ts.width) * 0.5f, pad_y, sz, c_white, true);
    }

    // 2. Top-right: Channel local logo.png OR fallback watermark "LOCAL TV"
    const LogoTexture* logo =
        (state.playback && !state.playback->logo_path.empty())
            ? get_local_logo(state.playback->logo_path)
            : nullptr;

    if (logo && logo->width > 0 && logo->height > 0) {
        const float max_w = std::round(132.0f * scale);
        const float max_h = std::round(56.0f * scale);
        const float ratio = std::min(max_w / static_cast<float>(logo->width),
                                     max_h / static_cast<float>(logo->height));
        const float draw_w = std::round(logo->width * ratio);
        const float draw_h = std::round(logo->height * ratio);
        gl_->draw_texture(logo->texture_id,
                          static_cast<float>(w) - pad_x - draw_w,
                          pad_y,
                          draw_w, draw_h,
                          Color{1.0f, 1.0f, 1.0f, 0.92f});
    } else {
        const int wm_sz = static_cast<int>(std::round(13.0f * scale));
        const std::string wm = "LOCAL TV";
        const TextSize ws = text_->measure(wm, wm_sz);
        const float wx = static_cast<float>(w) - pad_x - static_cast<float>(ws.width);
        const float wy = pad_y;
        const float pulse = 0.45f + 0.55f * (0.5f + 0.5f * std::sin(state.now_ms * 0.0026f));
        const float dot = std::round(6.0f * scale);
        gl_->draw_rect(wx - dot - 7.0f * scale,
                       wy + (ws.height - dot) * 0.5f,
                       dot, dot,
                       Color{c_onair.r, c_onair.g, c_onair.b, pulse});
        text_->draw(wm, wx, wy, wm_sz, Color{1.0f, 1.0f, 1.0f, 0.78f}, true);
    }

    // 3. Bottom-left: Persistent TV Clock + Temperature ("HH:MM  22°" or "HH:MM  --°")
    const int clock_sz = static_cast<int>(std::round(24.0f * scale));
    const std::string clock_text =
        format_local_time_hhmm() + "  " + state.weather.formatted_temperature();
    const TextSize clock_metrics = text_->measure(clock_text, clock_sz);
    const float clock_x = pad_x;
    const float clock_y = static_cast<float>(h) - pad_y - static_cast<float>(clock_metrics.height);
    text_->draw(clock_text, clock_x, clock_y, clock_sz, c_white, true);

    // 4. Transient channel switch banner ("AHORA" + channel + item title)
    if (state.show_banner && state.playback) {
        const int eye_sz = static_cast<int>(std::round(11.0f * scale));
        const int name_sz = static_cast<int>(std::round(18.0f * scale));
        const int sub_sz = static_cast<int>(std::round(13.0f * scale));
        const int max_banner_w = std::max(120, static_cast<int>(w * 0.72f));

        const std::string eyebrow =
            (state.playback->source_type == ChannelSourceType::Stream)
                ? ("AHORA · CANAL " + format_channel_number(state.playback->channel_number) + " · EN VIVO")
                : ("AHORA · CANAL " + format_channel_number(state.playback->channel_number));
        const std::string ch_title = state.playback->channel_name;
        const std::string item_line =
            (state.playback->source_type == ChannelSourceType::Local &&
             !state.playback->item_title.empty() &&
             state.playback->item_title != state.playback->channel_name)
                ? state.playback->item_title
                : "";

        float base_y = clock_y - std::round(14.0f * scale);
        if (!item_line.empty()) {
            const TextSize ss = text_->measure(item_line, sub_sz);
            base_y -= static_cast<float>(ss.height);
            text_->draw(item_line, pad_x, base_y, sub_sz, c_muted, true, max_banner_w);
            base_y -= std::round(4.0f * scale);
        }
        const TextSize ns = text_->measure(ch_title, name_sz);
        base_y -= static_cast<float>(ns.height);
        text_->draw(ch_title, pad_x, base_y, name_sz, c_white, true, max_banner_w);

        const TextSize es = text_->measure(eyebrow, eye_sz);
        base_y -= static_cast<float>(es.height) + std::round(3.0f * scale);
        text_->draw(eyebrow, pad_x, base_y, eye_sz, c_muted, true, max_banner_w);
    }

    // 5. Transient volume indicator (top-left)
    if (state.show_volume_osd) {
        const int vol_sz = static_cast<int>(std::round(14.0f * scale));
        const std::string vol_label = state.muted
            ? "SILENCIO"
            : ("VOL " + std::to_string(state.volume) + "%");
        text_->draw(vol_label, pad_x, pad_y, vol_sz, c_white, true);
        const float bar_w = std::round(100.0f * scale);
        const float bar_h = std::round(4.0f * scale);
        const float bar_y = pad_y + std::round(22.0f * scale);
        gl_->draw_rect(pad_x, bar_y, bar_w, bar_h, Color::from_rgb8(255, 255, 255, 65));
        if (!state.muted) {
            gl_->draw_rect(pad_x, bar_y, bar_w * (state.volume / 100.0f), bar_h, c_accent);
        }
    }
}

GridMetrics UiRenderer::render_channel_grid(const Rect& viewport,
                                            int surface_h,
                                            const GridRenderState& state) {
    GridMetrics metrics;
    if (!gl_ || !text_) return metrics;

    gl_->begin_viewport(viewport.x, viewport.y, viewport.w, viewport.h, surface_h);

    const int w = viewport.w;
    const int h = viewport.h;
    const float scale = std::clamp(static_cast<float>(h) / 480.0f, 0.72f, 1.8f);

    const Color c_bg = state.is_osd_overlay
        ? Color::from_rgb8(8, 8, 8, 224)
        : Color::from_rgb8(10, 10, 10, 255);
    const Color c_surface = Color::from_rgb8(20, 20, 20, 255);
    const Color c_surface_hi = Color::from_rgb8(34, 44, 66, 255);
    const Color c_border = Color::from_rgb8(255, 255, 255, 36);
    const Color c_accent = Color::from_rgb8(47, 111, 237, 255);  // #2f6fed
    const Color c_onair = Color::from_rgb8(225, 29, 46, 255);    // #e11d2e
    const Color c_white = Color::from_rgb8(255, 255, 255, 255);
    const Color c_muted = Color::from_rgb8(255, 255, 255, 160);

    // Panel bounds: full viewport on dual-screen bottom panel; centered/left drawer in OSD mode
    float panel_x = 0.0f;
    float panel_y = 0.0f;
    float panel_w = static_cast<float>(w);
    float panel_h = static_cast<float>(h);

    if (state.is_osd_overlay) {
        gl_->draw_rect(0, 0, static_cast<float>(w), static_cast<float>(h),
                       Color::from_rgb8(0, 0, 0, 155));
        panel_w = std::min(static_cast<float>(w) - 32.0f * scale, std::max(320.0f, w * 0.62f));
        panel_h = static_cast<float>(h) - 32.0f * scale;
        panel_x = (static_cast<float>(w) - panel_w) * 0.5f;
        panel_y = 16.0f * scale;
    }

    gl_->draw_rect(panel_x, panel_y, panel_w, panel_h, c_bg);
    if (state.is_osd_overlay) {
        // Subtle 1px panel outline
        gl_->draw_rect(panel_x, panel_y, panel_w, 1.0f, c_border);
        gl_->draw_rect(panel_x, panel_y + panel_h - 1.0f, panel_w, 1.0f, c_border);
        gl_->draw_rect(panel_x, panel_y, 1.0f, panel_h, c_border);
        gl_->draw_rect(panel_x + panel_w - 1.0f, panel_y, 1.0f, panel_h, c_border);
    }

    const float pad = std::round(14.0f * scale);
    const int header_h = static_cast<int>(std::round(56.0f * scale));
    const int footer_h = static_cast<int>(std::round(34.0f * scale));
    const int row_h = static_cast<int>(std::round(56.0f * scale));

    // Header: GRILLA / CANALES
    const int eye_sz = static_cast<int>(std::round(11.0f * scale));
    const int title_sz = static_cast<int>(std::round(19.0f * scale));
    text_->draw("GRILLA", panel_x + pad, panel_y + std::round(8.0f * scale), eye_sz, c_muted, false);
    text_->draw("CANALES", panel_x + pad, panel_y + std::round(24.0f * scale), title_sz, c_white, false);

    const size_t total = state.channels ? state.channels->size() : 0;
    const std::string count_str = std::to_string(total) + (total == 1 ? " CANAL" : " CANALES");
    const TextSize cs = text_->measure(count_str, eye_sz);
    text_->draw(count_str,
                panel_x + panel_w - pad - static_cast<float>(cs.width),
                panel_y + std::round(28.0f * scale),
                eye_sz, c_muted, false);
    gl_->draw_rect(panel_x, panel_y + header_h - 1.0f, panel_w, 1.0f, c_border);

    metrics.list_top_y = static_cast<int>(panel_y) + header_h;
    metrics.list_height = std::max(0, static_cast<int>(panel_h) - header_h - footer_h);
    metrics.row_height = row_h;

    if (!state.channels || state.channels->empty()) {
        const int msg_sz = static_cast<int>(std::round(14.0f * scale));
        text_->draw("Sin canales disponibles",
                    panel_x + pad,
                    static_cast<float>(metrics.list_top_y) + pad,
                    msg_sz, c_muted, false);
    } else {
        gl_->set_clip(static_cast<int>(panel_x), metrics.list_top_y,
                      static_cast<int>(panel_w), metrics.list_height);

        const int num_sz = static_cast<int>(std::round(11.0f * scale));
        const int ch_sz = static_cast<int>(std::round(15.0f * scale));
        const int tag_sz = static_cast<int>(std::round(11.0f * scale));

        for (size_t i = 0; i < state.channels->size(); ++i) {
            const int row_y = metrics.list_top_y + static_cast<int>(i) * row_h - state.scroll_offset_px;
            if (row_y + row_h < metrics.list_top_y || row_y > metrics.list_top_y + metrics.list_height) {
                continue;
            }

            const Channel& ch = (*state.channels)[i];
            const bool is_active = (static_cast<int>(i) == state.active_channel_index);
            const bool is_focused = (static_cast<int>(i) == state.focused_index);

            const float rx = panel_x + std::round(8.0f * scale);
            const float ry = static_cast<float>(row_y) + std::round(3.0f * scale);
            const float rw = panel_w - std::round(16.0f * scale);
            const float rh = static_cast<float>(row_h) - std::round(6.0f * scale);

            gl_->draw_rect(rx, ry, rw, rh, is_focused ? c_surface_hi : c_surface);
            if (is_focused) {
                gl_->draw_rect(rx, ry, std::round(4.0f * scale), rh, c_accent);
            } else if (is_active) {
                gl_->draw_rect(rx, ry, std::round(3.0f * scale), rh, c_onair);
            }

            // Optional local logo thumbnail on the left
            float text_left = rx + std::round(14.0f * scale);
            const LogoTexture* thumb = get_local_logo(ch.logo_path);
            if (thumb && thumb->width > 0 && thumb->height > 0) {
                const float box_w = std::round(44.0f * scale);
                const float box_h = rh - std::round(12.0f * scale);
                const float ratio = std::min(box_w / static_cast<float>(thumb->width),
                                             box_h / static_cast<float>(thumb->height));
                const float dw = thumb->width * ratio;
                const float dh = thumb->height * ratio;
                gl_->draw_texture(thumb->texture_id,
                                  text_left + (box_w - dw) * 0.5f,
                                  ry + (rh - dh) * 0.5f,
                                  dw, dh);
                text_left += box_w + std::round(10.0f * scale);
            }

            // Right side tags: ON AIR and/or EN VIVO
            float right_cursor = rx + rw - std::round(12.0f * scale);
            if (is_active) {
                const std::string onair_label = "ON AIR";
                const TextSize os = text_->measure(onair_label, tag_sz);
                right_cursor -= static_cast<float>(os.width);
                text_->draw(onair_label, right_cursor, ry + (rh - os.height) * 0.5f, tag_sz, c_white, false);
                const float dot = std::round(6.0f * scale);
                right_cursor -= dot + std::round(6.0f * scale);
                gl_->draw_rect(right_cursor, ry + (rh - dot) * 0.5f, dot, dot, c_onair);
                right_cursor -= std::round(10.0f * scale);
            }
            if (ch.source_type == ChannelSourceType::Stream) {
                const std::string live_label = "EN VIVO";
                const TextSize ls = text_->measure(live_label, tag_sz);
                const float pill_w = static_cast<float>(ls.width) + std::round(10.0f * scale);
                const float pill_h = static_cast<float>(ls.height) + std::round(4.0f * scale);
                right_cursor -= pill_w;
                gl_->draw_rect(right_cursor, ry + (rh - pill_h) * 0.5f, pill_w, pill_h,
                               Color::from_rgb8(47, 111, 237, 175));
                text_->draw(live_label,
                            right_cursor + std::round(5.0f * scale),
                            ry + (rh - ls.height) * 0.5f,
                            tag_sz, c_white, false);
                right_cursor -= std::round(8.0f * scale);
            }

            const int avail_w = std::max(60, static_cast<int>(right_cursor - text_left));
            const std::string ch_num = "CANAL " + format_channel_number(ch.number);
            text_->draw(ch_num, text_left, ry + std::round(6.0f * scale), num_sz, c_muted, false, avail_w);

            std::string main_line = ch.name;
            if (is_active && ch.source_type == ChannelSourceType::Local && !state.active_item_title.empty()) {
                main_line += " · " + state.active_item_title;
            }
            text_->draw(main_line, text_left, ry + std::round(22.0f * scale), ch_sz, c_white, false, avail_w);
        }

        gl_->clear_clip();
    }

    // Footer control hints
    const float foot_y = panel_y + panel_h - static_cast<float>(footer_h);
    gl_->draw_rect(panel_x, foot_y, panel_w, 1.0f, c_border);
    const int hint_sz = static_cast<int>(std::round(11.0f * scale));
    const std::string hints = state.is_osd_overlay
        ? "↑↓ NAVEGAR   A VER   B CERRAR   L1/R1 ZAP"
        : (state.has_touch
               ? "TOCA UN CANAL · ↑↓ NAVEGAR · A VER · L1/R1 ZAP"
               : "↑↓ NAVEGAR   A VER   L1/R1 ZAP   SEL+ST SALIR");
    text_->draw(hints, panel_x + pad, foot_y + std::round(10.0f * scale),
                hint_sz, c_muted, false, static_cast<int>(panel_w - 2 * pad));

    return metrics;
}

}  // namespace localtv
