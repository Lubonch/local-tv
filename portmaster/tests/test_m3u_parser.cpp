#include "m3u_parser.hpp"
#include "test_framework.hpp"

#include <filesystem>
#include <fstream>

using namespace localtv;
namespace fs = std::filesystem;

TEST_CASE(m3u_parses_extinf_and_ignores_remote_tvg_logo) {
    const std::string m3u =
        "\xEF\xBB\xBF#EXTM3U\r\n"
        "#EXTINF:-1 tvg-name=\"Canal Noticias\" tvg-logo=\"https://cdn.example.com/news.png\" group-title=\"Noticias\",Noticias 24\r\n"
        "https://live.example.com/noticias/index.m3u8\r\n"
        "# Comment line\r\n"
        "not_a_valid_url_line\r\n"
        "#EXTINF:-1 tvg-name=\"Solo TvgName\",\r\n"
        "http://live.example.com/music.ts\r\n";

    auto channels = parse_m3u_content(m3u, "", "", "iptv");
    EXPECT_EQ(channels.size(), size_t{2});

    EXPECT_EQ(channels[0].name, std::string("Noticias 24"));
    EXPECT_EQ(channels[0].group_title, std::string("Noticias"));
    EXPECT_EQ(channels[0].stream_url, std::string("https://live.example.com/noticias/index.m3u8"));
    // Strictly local logos: remote https:// tvg-logo MUST NOT be kept
    EXPECT_TRUE(channels[0].logo_path.empty());

    EXPECT_EQ(channels[1].name, std::string("Solo TvgName"));
    EXPECT_EQ(channels[1].stream_url, std::string("http://live.example.com/music.ts"));
}

TEST_CASE(m3u_resolves_local_tvg_logo_path) {
    fs::path tmp = fs::temp_directory_path() / "localtv_test_m3u_local_logo";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp / "logos");
    {
        std::ofstream ofs(tmp / "logos" / "canal1.png", std::ios::binary);
        ofs << "png";
    }

    const std::string m3u =
        "#EXTM3U\n"
        "#EXTINF:-1 tvg-logo=\"logos/canal1.png\",Canal Uno\n"
        "https://live.example.com/c1.m3u8\n";

    auto channels = parse_m3u_content(m3u, tmp.string(), tmp.string(), "lista");
    EXPECT_EQ(channels.size(), size_t{1});
    EXPECT_FALSE(channels[0].logo_path.empty());
    EXPECT_TRUE(channels[0].logo_path.find("canal1.png") != std::string::npos);

    fs::remove_all(tmp, ec);
}

TEST_CASE(m3u_parses_plain_url_list) {
    const std::string m3u =
        "https://example.org/streams/arcade.m3u8\n"
        "\n"
        "rtsp://192.168.1.50/cam01\n";
    auto channels = parse_m3u_content(m3u, "", "", "plain");
    EXPECT_EQ(channels.size(), size_t{2});
    EXPECT_EQ(channels[0].name, std::string("arcade"));
    EXPECT_EQ(channels[1].name, std::string("cam01"));
}
