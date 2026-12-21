#include "weather_service.hpp"
#include "test_framework.hpp"

#include <filesystem>
#include <map>
#include <memory>
#include <vector>

using namespace localtv;
namespace fs = std::filesystem;

namespace {

class MockHttpClient : public HttpClient {
public:
    std::map<std::string, std::string> responses;
    std::vector<std::string> requested_urls;

    std::optional<std::string> get(const std::string& url, int /*timeout_sec*/) override {
        requested_urls.push_back(url);
        for (const auto& kv : responses) {
            if (url.find(kv.first) != std::string::npos) {
                return kv.second;
            }
        }
        return std::nullopt;
    }
};

}  // namespace

TEST_CASE(weather_uses_manual_coords_and_open_meteo) {
    fs::path tmp = fs::temp_directory_path() / "localtv_test_weather_manual";
    std::error_code ec;
    fs::remove_all(tmp, ec);

    AppConfig cfg;
    cfg.cache_dir = tmp.string();
    cfg.weather_city = "Rosario";
    cfg.weather_lat = -32.9442;
    cfg.weather_lon = -60.6505;

    auto mock = std::make_shared<MockHttpClient>();
    mock->responses["api.open-meteo.com"] =
        R"({"current":{"temperature_2m":23.6,"apparent_temperature":24.0,"weather_code":0}})";

    WeatherService svc(cfg, mock);
    WeatherSnapshot snap = svc.refresh_once(10000);

    EXPECT_TRUE(snap.available);
    EXPECT_EQ(snap.temperature_c, 24);
    EXPECT_EQ(snap.formatted_temperature(), std::string("24°"));
    // Must not call IP geolocation when coordinates are manually configured
    EXPECT_EQ(mock->requested_urls.size(), size_t{1});

    fs::remove_all(tmp, ec);
}

TEST_CASE(weather_fallbacks_geojs_to_ipwho_and_open_meteo_to_wttr) {
    fs::path tmp = fs::temp_directory_path() / "localtv_test_weather_fallback";
    std::error_code ec;
    fs::remove_all(tmp, ec);

    AppConfig cfg;
    cfg.cache_dir = tmp.string();

    auto mock = std::make_shared<MockHttpClient>();
    // geojs fails, ipwho succeeds; open-meteo fails, wttr succeeds
    mock->responses["ipwho.is"] =
        R"({"success":true,"latitude":-34.60,"longitude":-58.38,"city":"Buenos Aires"})";
    mock->responses["wttr.in"] =
        R"({"current_condition":[{"temp_C":"19","FeelsLikeC":"18"}]})";

    WeatherService svc(cfg, mock);
    WeatherSnapshot snap = svc.refresh_once(20000);

    EXPECT_TRUE(snap.available);
    EXPECT_EQ(snap.temperature_c, 19);
    EXPECT_EQ(snap.formatted_temperature(), std::string("19°"));
    EXPECT_EQ(snap.location, std::string("Buenos Aires"));

    fs::remove_all(tmp, ec);
}

TEST_CASE(weather_offline_uses_fresh_cache_then_degrades_to_dashes) {
    fs::path tmp = fs::temp_directory_path() / "localtv_test_weather_offline";
    std::error_code ec;
    fs::remove_all(tmp, ec);

    AppConfig cfg;
    cfg.cache_dir = tmp.string();
    cfg.weather_lat = -34.60;
    cfg.weather_lon = -58.38;

    auto online_mock = std::make_shared<MockHttpClient>();
    online_mock->responses["api.open-meteo.com"] =
        R"({"current":{"temperature_2m":21.2,"weather_code":1}})";
    WeatherService online_svc(cfg, online_mock, 3600);
    WeatherSnapshot first = online_svc.refresh_once(50000);
    EXPECT_TRUE(first.available);
    EXPECT_EQ(first.temperature_c, 21);

    // Offline client: fresh cache (<3600s) is served
    auto offline_mock = std::make_shared<MockHttpClient>();
    WeatherService offline_svc(cfg, offline_mock, 3600);
    WeatherSnapshot cached = offline_svc.refresh_once(51000);
    EXPECT_TRUE(cached.available);
    EXPECT_TRUE(cached.from_cache);
    EXPECT_EQ(cached.formatted_temperature(), std::string("21°"));

    // Stale cache (>3600s) degrades cleanly to "--°"
    WeatherSnapshot expired = offline_svc.refresh_once(60000);
    EXPECT_FALSE(expired.available);
    EXPECT_EQ(expired.formatted_temperature(), std::string("--°"));

    fs::remove_all(tmp, ec);
}

TEST_CASE(weather_geocodes_manual_city_without_ip_fallback) {
    fs::path tmp = fs::temp_directory_path() / "localtv_test_weather_city";
    std::error_code ec;
    fs::remove_all(tmp, ec);

    AppConfig cfg;
    cfg.cache_dir = tmp.string();
    cfg.weather_city = "Córdoba";

    auto mock = std::make_shared<MockHttpClient>();
    mock->responses["https://geocoding-api.open-meteo.com"] =
        R"({"results":[{"name":"Córdoba","latitude":-31.4201,"longitude":-64.1888}]})";
    mock->responses["https://api.open-meteo.com"] =
        R"({"current":{"temperature_2m":27.4,"weather_code":2}})";

    WeatherService svc(cfg, mock);
    WeatherSnapshot snap = svc.refresh_once(30000);

    EXPECT_TRUE(snap.available);
    EXPECT_EQ(snap.temperature_c, 27);
    EXPECT_EQ(snap.formatted_temperature(), std::string("27°"));
    EXPECT_EQ(snap.location, std::string("Córdoba"));
    EXPECT_EQ(mock->requested_urls.size(), size_t{2});

    fs::remove_all(tmp, ec);
}
