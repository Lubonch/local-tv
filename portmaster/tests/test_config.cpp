#include "config.hpp"
#include "test_framework.hpp"

#include <cstdlib>

using namespace localtv;

TEST_CASE(config_defaults_and_relative_paths) {
    AppConfig cfg = parse_config_string("", "/roms/ports/localtv");
    EXPECT_EQ(cfg.channels_dir, std::string("/roms/ports/localtv/channels"));
    EXPECT_EQ(cfg.cache_dir, std::string("/roms/ports/localtv/cache"));
    EXPECT_TRUE(cfg.display_mode == DisplayMode::Auto);
    EXPECT_FALSE(cfg.swap_screens);
    EXPECT_EQ(cfg.weather_refresh_seconds, 3600);
    EXPECT_NEAR(cfg.stick_deadzone, 0.45f, 0.001f);
}

TEST_CASE(config_parses_values_and_validates_coords) {
    const std::string ini = R"(
        # Comment
        channels_dir = /roms/videos/channels
        display_mode = stacked
        swap_screens = true
        weather_city = Buenos Aires
        weather_lat = -34.6037
        weather_lon = -58.3816
        initial_volume = 85
        stick_deadzone = 0.55
    )";
    AppConfig cfg = parse_config_string(ini, "/roms/ports/localtv");
    EXPECT_EQ(cfg.channels_dir, std::string("/roms/videos/channels"));
    EXPECT_TRUE(cfg.display_mode == DisplayMode::Stacked);
    EXPECT_TRUE(cfg.swap_screens);
    EXPECT_EQ(cfg.weather_city, std::string("Buenos Aires"));
    EXPECT_TRUE(cfg.weather_lat.has_value());
    EXPECT_TRUE(cfg.weather_lon.has_value());
    EXPECT_NEAR(*cfg.weather_lat, -34.6037, 0.0001);
    EXPECT_NEAR(*cfg.weather_lon, -58.3816, 0.0001);
    EXPECT_EQ(cfg.initial_volume, 85);
    EXPECT_NEAR(cfg.stick_deadzone, 0.55f, 0.001f);
}

TEST_CASE(config_discards_incomplete_coordinates) {
    const std::string ini = "weather_lat = -34.60\n";
    AppConfig cfg = parse_config_string(ini);
    EXPECT_FALSE(cfg.weather_lat.has_value());
    EXPECT_FALSE(cfg.weather_lon.has_value());
}

TEST_CASE(config_applies_environment_overrides) {
    setenv("LOCALTV_CHANNELS_DIR", "/sd/my_channels", 1);
    setenv("LOCALTV_DISPLAY_MODE", "dual", 1);
    setenv("LOCALTV_SWAP_SCREENS", "true", 1);

    AppConfig cfg = load_config("", "/roms/ports/localtv", true);

    unsetenv("LOCALTV_CHANNELS_DIR");
    unsetenv("LOCALTV_DISPLAY_MODE");
    unsetenv("LOCALTV_SWAP_SCREENS");

    EXPECT_EQ(cfg.channels_dir, std::string("/sd/my_channels"));
    EXPECT_TRUE(cfg.display_mode == DisplayMode::Dual);
    EXPECT_TRUE(cfg.swap_screens);
}
