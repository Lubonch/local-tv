#include "weather_service.hpp"

#include <cctype>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace localtv {
namespace {

int64_t current_unix_epoch() {
    return static_cast<int64_t>(std::time(nullptr));
}

std::string url_encode(const std::string& value) {
    std::ostringstream oss;
    oss << std::hex << std::uppercase;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            oss << static_cast<char>(c);
        } else if (c == ' ') {
            oss << "%20";
        } else {
            oss << '%' << std::setw(2) << std::setfill('0') << static_cast<int>(c);
        }
    }
    return oss.str();
}

// Lightweight JSON extractors for known keys in geojs / ipwho / open-meteo / wttr responses.
std::optional<double> json_extract_number(const std::string& json,
                                          const std::string& key,
                                          size_t start_pos = 0) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern, start_pos);
    if (pos == std::string::npos) return std::nullopt;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return std::nullopt;
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (pos >= json.size()) return std::nullopt;

    bool quoted = false;
    if (json[pos] == '"') {
        quoted = true;
        ++pos;
    }
    size_t end = pos;
    while (end < json.size() &&
           (std::isdigit(static_cast<unsigned char>(json[end])) ||
            json[end] == '-' || json[end] == '+' || json[end] == '.' ||
            json[end] == 'e' || json[end] == 'E')) {
        ++end;
    }
    if (end == pos) return std::nullopt;
    if (quoted && (end >= json.size() || json[end] != '"')) return std::nullopt;

    try {
        double v = std::stod(json.substr(pos, end - pos));
        if (!std::isfinite(v)) return std::nullopt;
        return v;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::string> json_extract_string(const std::string& json,
                                               const std::string& key,
                                               size_t start_pos = 0) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern, start_pos);
    if (pos == std::string::npos) return std::nullopt;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return std::nullopt;
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (pos >= json.size() || json[pos] != '"') return std::nullopt;
    ++pos;
    std::string out;
    while (pos < json.size()) {
        char c = json[pos++];
        if (c == '\\' && pos < json.size()) {
            char next = json[pos++];
            if (next == '"' || next == '\\' || next == '/') out.push_back(next);
            else if (next == 'n') out.push_back(' ');
            else out.push_back(next);
        } else if (c == '"') {
            return out;
        } else {
            out.push_back(c);
        }
    }
    return std::nullopt;
}

std::optional<bool> json_extract_bool(const std::string& json, const std::string& key) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return std::nullopt;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return std::nullopt;
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (json.compare(pos, 4, "true") == 0) return true;
    if (json.compare(pos, 5, "false") == 0) return false;
    return std::nullopt;
}

std::string wmo_description(int code) {
    switch (code) {
        case 0: return "Despejado";
        case 1: return "Mayormente despejado";
        case 2: return "Parcialmente nublado";
        case 3: return "Nublado";
        case 45: case 48: return "Niebla";
        case 51: case 53: case 55: return "Llovizna";
        case 61: case 63: case 65: return "Lluvia";
        case 71: case 73: case 75: case 77: return "Nieve";
        case 80: case 81: case 82: return "Chubascos";
        case 95: case 96: case 99: return "Tormenta";
        default: return "";
    }
}

}  // namespace

std::string WeatherSnapshot::formatted_temperature() const {
    if (!available) {
        return "--°";
    }
    return std::to_string(temperature_c) + "°";
}

WeatherService::WeatherService(const AppConfig& config,
                               std::shared_ptr<HttpClient> http_client,
                               int64_t cache_max_age_sec)
    : config_(config),
      http_(std::move(http_client)),
      cache_max_age_sec_(cache_max_age_sec) {
    if (auto cached = load_cache(current_unix_epoch())) {
        snapshot_ = *cached;
    }
}

WeatherService::~WeatherService() {
    stop();
}

void WeatherService::start() {
    if (running_.exchange(true)) {
        return;
    }
    worker_ = std::thread([this]() {
        while (running_.load()) {
            refresh_once();
            std::unique_lock<std::mutex> lock(cv_mutex_);
            cv_.wait_for(lock,
                         std::chrono::seconds(std::max(300, config_.weather_refresh_seconds)),
                         [this]() { return !running_.load(); });
        }
    });
}

void WeatherService::stop() {
    if (!running_.exchange(false)) {
        return;
    }
    cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

WeatherSnapshot WeatherService::current() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_;
}

std::string WeatherService::cache_file_path() const {
    if (config_.cache_dir.empty()) {
        return "";
    }
    return (std::filesystem::path(config_.cache_dir) / "weather_cache.txt").string();
}

std::optional<WeatherSnapshot> WeatherService::load_cache(int64_t now_epoch) const {
    const std::string path = cache_file_path();
    if (path.empty()) return std::nullopt;

    std::ifstream ifs(path);
    if (!ifs.is_open()) return std::nullopt;

    WeatherSnapshot snap;
    std::string line;
    if (!std::getline(ifs, line)) return std::nullopt;
    try {
        snap.updated_epoch = std::stoll(line);
    } catch (...) {
        return std::nullopt;
    }
    if (now_epoch > 0 && (now_epoch - snap.updated_epoch) > cache_max_age_sec_) {
        return std::nullopt;
    }

    if (!std::getline(ifs, line)) return std::nullopt;
    try {
        snap.temperature_c = std::stoi(line);
    } catch (...) {
        return std::nullopt;
    }

    std::getline(ifs, snap.location);
    std::getline(ifs, snap.description);
    snap.available = true;
    snap.from_cache = true;
    return snap;
}

void WeatherService::save_cache(const WeatherSnapshot& snap) const {
    if (!snap.available) return;
    const std::string path = cache_file_path();
    if (path.empty()) return;

    std::error_code ec;
    std::filesystem::path p(path);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    std::ofstream ofs(path, std::ios::trunc);
    if (!ofs.is_open()) return;
    ofs << snap.updated_epoch << '\n'
        << snap.temperature_c << '\n'
        << snap.location << '\n'
        << snap.description << '\n';
}

std::optional<WeatherService::ResolvedCoords> WeatherService::geocode_city(const std::string& city) {
    if (!http_ || city.empty()) return std::nullopt;
    const std::string url =
        "https://geocoding-api.open-meteo.com/v1/search?name=" + url_encode(city) +
        "&count=1&language=es&format=json";
    auto body = http_->get(url, 6);
    if (!body) return std::nullopt;

    size_t results_pos = body->find("\"results\"");
    if (results_pos == std::string::npos) return std::nullopt;

    auto lat = json_extract_number(*body, "latitude", results_pos);
    auto lon = json_extract_number(*body, "longitude", results_pos);
    if (!lat || !lon || std::abs(*lat) > 90.0 || std::abs(*lon) > 180.0) {
        return std::nullopt;
    }
    auto name = json_extract_string(*body, "name", results_pos);
    return ResolvedCoords{*lat, *lon, name.value_or(city)};
}

std::optional<WeatherService::ResolvedCoords> WeatherService::geolocate_by_ip() {
    if (!http_) return std::nullopt;

    // 1. Primary IP geolocation: get.geojs.io
    if (auto body = http_->get("https://get.geojs.io/v1/ip/geo.json", 5)) {
        auto lat = json_extract_number(*body, "latitude");
        auto lon = json_extract_number(*body, "longitude");
        if (lat && lon && std::abs(*lat) <= 90.0 && std::abs(*lon) <= 180.0) {
            auto city = json_extract_string(*body, "city");
            return ResolvedCoords{*lat, *lon, city.value_or("Tu ubicación")};
        }
    }

    // 2. Fallback IP geolocation: ipwho.is
    if (auto body = http_->get("https://ipwho.is/", 5)) {
        auto ok = json_extract_bool(*body, "success");
        if (!ok.has_value() || *ok) {
            auto lat = json_extract_number(*body, "latitude");
            auto lon = json_extract_number(*body, "longitude");
            if (lat && lon && std::abs(*lat) <= 90.0 && std::abs(*lon) <= 180.0) {
                auto city = json_extract_string(*body, "city");
                return ResolvedCoords{*lat, *lon, city.value_or("Tu ubicación")};
            }
        }
    }

    return std::nullopt;
}

std::optional<WeatherService::ResolvedCoords> WeatherService::resolve_coordinates() {
    if (config_.weather_lat.has_value() && config_.weather_lon.has_value()) {
        std::string loc = config_.weather_city.empty() ? "Ubicación configurada" : config_.weather_city;
        return ResolvedCoords{*config_.weather_lat, *config_.weather_lon, loc};
    }
    if (!config_.weather_city.empty()) {
        if (auto c = geocode_city(config_.weather_city)) {
            return c;
        }
    }
    return geolocate_by_ip();
}

std::optional<WeatherSnapshot> WeatherService::fetch_open_meteo(double lat, double lon,
                                                                const std::string& location,
                                                                int64_t now_epoch) {
    if (!http_) return std::nullopt;
    std::ostringstream url;
    url << "https://api.open-meteo.com/v1/forecast?latitude=" << std::fixed << std::setprecision(4)
        << lat << "&longitude=" << lon
        << "&current=temperature_2m,apparent_temperature,weather_code&timezone=auto";

    auto body = http_->get(url.str(), 8);
    if (!body) return std::nullopt;

    size_t current_pos = body->find("\"current\"");
    if (current_pos == std::string::npos) return std::nullopt;

    auto temp = json_extract_number(*body, "temperature_2m", current_pos);
    if (!temp) return std::nullopt;

    auto code = json_extract_number(*body, "weather_code", current_pos);

    WeatherSnapshot snap;
    snap.available = true;
    snap.temperature_c = static_cast<int>(std::lround(*temp));
    snap.location = location.empty() ? "Tu ubicación" : location;
    snap.description = code ? wmo_description(static_cast<int>(*code)) : "";
    snap.updated_epoch = now_epoch;
    snap.from_cache = false;
    return snap;
}

std::optional<WeatherSnapshot> WeatherService::fetch_wttr(double lat, double lon,
                                                          const std::string& location,
                                                          int64_t now_epoch) {
    if (!http_) return std::nullopt;
    std::ostringstream url;
    url << "https://wttr.in/" << std::fixed << std::setprecision(4) << lat << "," << lon
        << "?format=j1&lang=es";

    auto body = http_->get(url.str(), 8);
    if (!body) return std::nullopt;

    size_t cc_pos = body->find("\"current_condition\"");
    if (cc_pos == std::string::npos) return std::nullopt;

    auto temp = json_extract_number(*body, "temp_C", cc_pos);
    if (!temp) return std::nullopt;

    WeatherSnapshot snap;
    snap.available = true;
    snap.temperature_c = static_cast<int>(std::lround(*temp));
    snap.location = location.empty() ? "Tu ubicación" : location;
    snap.updated_epoch = now_epoch;
    snap.from_cache = false;
    return snap;
}

WeatherSnapshot WeatherService::refresh_once(int64_t now_epoch) {
    const int64_t ts = (now_epoch > 0) ? now_epoch : current_unix_epoch();

    if (auto coords = resolve_coordinates()) {
        std::optional<WeatherSnapshot> fresh =
            fetch_open_meteo(coords->lat, coords->lon, coords->location, ts);
        if (!fresh) {
            fresh = fetch_wttr(coords->lat, coords->lon, coords->location, ts);
        }
        if (fresh) {
            save_cache(*fresh);
            std::lock_guard<std::mutex> lock(mutex_);
            snapshot_ = *fresh;
            return snapshot_;
        }
    }

    // Offline / provider failure: keep fresh cache if valid, else degrade cleanly to "--°"
    if (auto cached = load_cache(ts)) {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot_ = *cached;
        return snapshot_;
    }

    WeatherSnapshot unavailable;
    unavailable.available = false;
    unavailable.updated_epoch = ts;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot_ = unavailable;
    }
    return unavailable;
}

}  // namespace localtv
