#pragma once

#include "config.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace localtv {

struct WeatherSnapshot {
    bool available = false;
    int temperature_c = 0;
    std::string location;
    std::string description;
    int64_t updated_epoch = 0;
    bool from_cache = false;

    // Formats temperature for TV HUD ("22°" or "--°").
    std::string formatted_temperature() const;
};

class HttpClient {
public:
    virtual ~HttpClient() = default;
    virtual std::optional<std::string> get(const std::string& url, int timeout_sec) = 0;
};

class WeatherService {
public:
    WeatherService(const AppConfig& config,
                   std::shared_ptr<HttpClient> http_client,
                   int64_t cache_max_age_sec = 10800);
    ~WeatherService();

    // Starts non-blocking background refresh loop (initial fetch + hourly refresh).
    void start();
    void stop();

    // Synchronous single refresh pass (also used by unit tests).
    WeatherSnapshot refresh_once(int64_t now_epoch = 0);

    // Thread-safe read of the latest weather state.
    WeatherSnapshot current() const;

private:
    struct ResolvedCoords {
        double lat = 0.0;
        double lon = 0.0;
        std::string location;
    };

    std::optional<ResolvedCoords> resolve_coordinates();
    std::optional<ResolvedCoords> geocode_city(const std::string& city);
    std::optional<ResolvedCoords> geolocate_by_ip();
    std::optional<WeatherSnapshot> fetch_open_meteo(double lat, double lon,
                                                    const std::string& location,
                                                    int64_t now_epoch);
    std::optional<WeatherSnapshot> fetch_wttr(double lat, double lon,
                                              const std::string& location,
                                              int64_t now_epoch);

    std::optional<WeatherSnapshot> load_cache(int64_t now_epoch) const;
    void save_cache(const WeatherSnapshot& snap) const;
    std::string cache_file_path() const;

    AppConfig config_;
    std::shared_ptr<HttpClient> http_;
    int64_t cache_max_age_sec_;

    mutable std::mutex mutex_;
    WeatherSnapshot snapshot_;

    std::mutex cv_mutex_;
    std::condition_variable cv_;
    std::atomic<bool> running_{false};
    std::thread worker_;
};

}  // namespace localtv
