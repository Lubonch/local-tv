#pragma once

#include "channel.hpp"
#include "display_layout.hpp"
#include "gl2d_renderer.hpp"
#include "text_renderer.hpp"
#include "weather_service.hpp"
#include "zapping_controller.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace localtv {

struct HudRenderState {
    std::optional<ActivePlayback> playback;
    PlaybackState playback_state = PlaybackState::Idle;
    std::string status_detail;
    std::string channels_dir;
    WeatherSnapshot weather;
    bool show_banner = false;
    bool show_volume_osd = false;
    int volume = 100;
    bool muted = false;
    uint32_t now_ms = 0;
};

struct GridRenderState {
    const std::vector<Channel>* channels = nullptr;
    int active_channel_index = -1;
    int focused_index = 0;
    int scroll_offset_px = 0;
    std::string active_item_title;
    bool is_osd_overlay = false;
    bool has_touch = false;
    uint32_t now_ms = 0;
};

struct GridMetrics {
    int list_top_y = 0;
    int list_height = 0;
    int row_height = 56;
};

class UiRenderer {
public:
    UiRenderer() = default;
    ~UiRenderer();

    void init(Gl2dRenderer* gl, TextRenderer* text);
    void shutdown();

    void render_hud(const Rect& viewport, int surface_h, const HudRenderState& state);
    GridMetrics render_channel_grid(const Rect& viewport, int surface_h, const GridRenderState& state);

private:
    struct LogoTexture {
        uint32_t texture_id = 0;
        int width = 0;
        int height = 0;
        bool attempted = false;
    };

    const LogoTexture* get_local_logo(const std::string& path);

    Gl2dRenderer* gl_ = nullptr;
    TextRenderer* text_ = nullptr;
    std::unordered_map<std::string, LogoTexture> logo_cache_;
};

}  // namespace localtv
