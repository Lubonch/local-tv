#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace localtv {
namespace {

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool parse_bool(const std::string& value, bool fallback) {
    const std::string lower = to_lower(trim(value));
    if (lower == "1" || lower == "true" || lower == "yes" || lower == "on") {
        return true;
    }
    if (lower == "0" || lower == "false" || lower == "no" || lower == "off") {
        return false;
    }
    return fallback;
}

std::optional<double> parse_double(const std::string& value) {
    const std::string t = trim(value);
    if (t.empty()) {
        return std::nullopt;
    }
    try {
        size_t idx = 0;
        double parsed = std::stod(t, &idx);
        if (idx != t.size() || !std::isfinite(parsed)) {
            return std::nullopt;
        }
        return parsed;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<int> parse_int(const std::string& value) {
    const std::string t = trim(value);
    if (t.empty()) {
        return std::nullopt;
    }
    try {
        size_t idx = 0;
        int parsed = std::stoi(t, &idx);
        if (idx != t.size()) {
            return std::nullopt;
        }
        return parsed;
    } catch (...) {
        return std::nullopt;
    }
}

std::string resolve_relative_path(const std::string& raw, const std::string& base_dir) {
    if (raw.empty() || base_dir.empty()) {
        return raw;
    }
    std::filesystem::path p(raw);
    if (p.is_absolute()) {
        return p.lexically_normal().string();
    }
    return (std::filesystem::path(base_dir) / p).lexically_normal().string();
}

}  // namespace

DisplayMode parse_display_mode(const std::string& value) {
    const std::string lower = to_lower(trim(value));
    if (lower == "dual") return DisplayMode::Dual;
    if (lower == "stacked") return DisplayMode::Stacked;
    if (lower == "single") return DisplayMode::Single;
    return DisplayMode::Auto;
}

std::string display_mode_to_string(DisplayMode mode) {
    switch (mode) {
        case DisplayMode::Auto: return "auto";
        case DisplayMode::Dual: return "dual";
        case DisplayMode::Stacked: return "stacked";
        case DisplayMode::Single: return "single";
    }
    return "auto";
}

AppConfig parse_config_string(const std::string& content, const std::string& base_dir) {
    AppConfig cfg;
    std::istringstream iss(content);
    std::string line;
    std::string section;

    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::string t = trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';') {
            continue;
        }
        if (t.front() == '[' && t.back() == ']') {
            section = to_lower(trim(t.substr(1, t.size() - 2)));
            continue;
        }
        const size_t eq = t.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        std::string key = to_lower(trim(t.substr(0, eq)));
        std::string val = trim(t.substr(eq + 1));

        // Strip optional surrounding quotes
        if (val.size() >= 2 &&
            ((val.front() == '"' && val.back() == '"') ||
             (val.front() == '\'' && val.back() == '\''))) {
            val = val.substr(1, val.size() - 2);
        }

        const std::string full_key = section.empty() ? key : (section + "." + key);

        if (key == "channels_dir" || full_key == "channels.dir") {
            if (!val.empty()) cfg.channels_dir = val;
        } else if (key == "display_mode" || full_key == "display.mode") {
            cfg.display_mode = parse_display_mode(val);
        } else if (key == "swap_screens" || full_key == "display.swap_screens") {
            cfg.swap_screens = parse_bool(val, cfg.swap_screens);
        } else if (key == "top_display_index" || full_key == "display.top_display_index") {
            if (auto v = parse_int(val)) cfg.top_display_index = *v;
        } else if (key == "bottom_display_index" || full_key == "display.bottom_display_index") {
            if (auto v = parse_int(val)) cfg.bottom_display_index = *v;
        } else if (key == "weather_city" || full_key == "weather.city") {
            cfg.weather_city = val;
        } else if (key == "weather_lat" || full_key == "weather.lat") {
            if (auto v = parse_double(val); v && std::abs(*v) <= 90.0) {
                cfg.weather_lat = *v;
            }
        } else if (key == "weather_lon" || full_key == "weather.lon") {
            if (auto v = parse_double(val); v && std::abs(*v) <= 180.0) {
                cfg.weather_lon = *v;
            }
        } else if (key == "weather_refresh_seconds" || full_key == "weather.refresh_seconds") {
            if (auto v = parse_int(val); v && *v >= 300) {
                cfg.weather_refresh_seconds = *v;
            }
        } else if (key == "cache_dir" || full_key == "paths.cache_dir") {
            if (!val.empty()) cfg.cache_dir = val;
        } else if (key == "font_path" || full_key == "ui.font_path") {
            cfg.font_path = val;
        } else if (key == "initial_volume" || full_key == "playback.initial_volume") {
            if (auto v = parse_int(val)) {
                cfg.initial_volume = std::clamp(*v, 0, 100);
            }
        } else if (key == "banner_duration_ms" || full_key == "ui.banner_duration_ms") {
            if (auto v = parse_int(val); v && *v >= 1000 && *v <= 15000) {
                cfg.banner_duration_ms = *v;
            }
        } else if (key == "network_timeout_sec" || full_key == "playback.network_timeout_sec") {
            if (auto v = parse_int(val); v && *v >= 3 && *v <= 60) {
                cfg.network_timeout_sec = *v;
            }
        } else if (key == "stick_deadzone" || full_key == "input.stick_deadzone") {
            if (auto v = parse_double(val); v && *v >= 0.40 && *v <= 0.90) {
                cfg.stick_deadzone = static_cast<float>(*v);
            }
        }
    }

    // Validate coordinate pair completeness
    if (cfg.weather_lat.has_value() != cfg.weather_lon.has_value()) {
        cfg.weather_lat.reset();
        cfg.weather_lon.reset();
    }

    if (!base_dir.empty()) {
        cfg.channels_dir = resolve_relative_path(cfg.channels_dir, base_dir);
        cfg.cache_dir = resolve_relative_path(cfg.cache_dir, base_dir);
        if (!cfg.font_path.empty()) {
            cfg.font_path = resolve_relative_path(cfg.font_path, base_dir);
        }
    }

    return cfg;
}

AppConfig load_config(const std::string& config_path,
                      const std::string& base_dir,
                      bool apply_env) {
    std::string content;
    if (!config_path.empty()) {
        std::ifstream ifs(config_path);
        if (ifs.is_open()) {
            std::ostringstream oss;
            oss << ifs.rdbuf();
            content = oss.str();
        }
    }

    AppConfig cfg = parse_config_string(content, base_dir);

    if (apply_env) {
        if (const char* env = std::getenv("LOCALTV_CHANNELS_DIR"); env && *env) {
            cfg.channels_dir = resolve_relative_path(env, base_dir);
        }
        if (const char* env = std::getenv("LOCALTV_DISPLAY_MODE"); env && *env) {
            cfg.display_mode = parse_display_mode(env);
        }
        if (const char* env = std::getenv("LOCALTV_SWAP_SCREENS"); env && *env) {
            cfg.swap_screens = parse_bool(env, cfg.swap_screens);
        }
        if (const char* env = std::getenv("LOCALTV_CACHE_DIR"); env && *env) {
            cfg.cache_dir = resolve_relative_path(env, base_dir);
        }
        if (const char* env = std::getenv("LOCALTV_FONT_PATH"); env && *env) {
            cfg.font_path = resolve_relative_path(env, base_dir);
        }
    }

    return cfg;
}

}  // namespace localtv
