#pragma once

#include <optional>
#include <string>

namespace localtv {

enum class DisplayMode {
    Auto,
    Dual,
    Stacked,
    Single
};

struct AppConfig {
    std::string channels_dir = "channels";
    DisplayMode display_mode = DisplayMode::Auto;
    bool swap_screens = false;
    int top_display_index = -1;
    int bottom_display_index = -1;
    std::string weather_city;
    std::optional<double> weather_lat;
    std::optional<double> weather_lon;
    int weather_refresh_seconds = 3600;
    std::string cache_dir = "cache";
    std::string font_path;
    int initial_volume = 100;
    int banner_duration_ms = 4000;
    int network_timeout_sec = 10;
    float stick_deadzone = 0.45f;
};

DisplayMode parse_display_mode(const std::string& value);
std::string display_mode_to_string(DisplayMode mode);

// Loads config.ini from path (if it exists) and applies environment overrides:
// LOCALTV_CHANNELS_DIR, LOCALTV_DISPLAY_MODE, LOCALTV_SWAP_SCREENS,
// LOCALTV_FONT_PATH, LOCALTV_CACHE_DIR.
AppConfig load_config(const std::string& config_path,
                      const std::string& base_dir = "",
                      bool apply_env = true);

// Parses INI text directly (useful for unit testing).
AppConfig parse_config_string(const std::string& content,
                              const std::string& base_dir = "");

}  // namespace localtv
