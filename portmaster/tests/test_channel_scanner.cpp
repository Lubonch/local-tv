#include "channel_scanner.hpp"
#include "test_framework.hpp"

#include <filesystem>
#include <fstream>
#include <string>

using namespace localtv;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path;
    explicit TempDir(const std::string& suffix) {
        path = fs::temp_directory_path() / ("localtv_test_" + suffix);
        std::error_code ec;
        fs::remove_all(path, ec);
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

void write_file(const fs::path& p, const std::string& content = "dummy") {
    fs::create_directories(p.parent_path());
    std::ofstream ofs(p, std::ios::binary);
    ofs << content;
}

}  // namespace

TEST_CASE(scanner_subfolders_recursive_logo_and_empty_skip) {
    TempDir tmp("scanner_basic");
    write_file(tmp.path / "10 - Noticias" / "clip1.mp4");
    write_file(tmp.path / "2 - Dibujos" / "logo.png");
    write_file(tmp.path / "2 - Dibujos" / "Season 1" / "ep01.mkv");
    write_file(tmp.path / "2 - Dibujos" / "notes.txt");
    fs::create_directories(tmp.path / "EmptyChannel");
    write_file(tmp.path / "EmptyChannel" / "readme.txt");

    ScanResult res = scan_channels_directory(tmp.path.string());
    EXPECT_EQ(res.local_channel_count, 2);
    EXPECT_EQ(res.stream_channel_count, 0);
    EXPECT_EQ(res.skipped_empty_folders, 1);
    EXPECT_EQ(res.channels.size(), size_t{2});

    // Natural sort: "2 - Dibujos" before "10 - Noticias"
    EXPECT_EQ(res.channels[0].name, std::string("2 - Dibujos"));
    EXPECT_EQ(res.channels[0].number, 1);
    EXPECT_FALSE(res.channels[0].logo_path.empty());
    EXPECT_EQ(res.channels[0].videos.size(), size_t{1});

    EXPECT_EQ(res.channels[1].name, std::string("10 - Noticias"));
    EXPECT_EQ(res.channels[1].number, 2);
    EXPECT_TRUE(res.channels[1].logo_path.empty());
    EXPECT_EQ(res.channels[1].videos.size(), size_t{1});
}

TEST_CASE(scanner_unifies_local_folders_and_m3u_playlists) {
    TempDir tmp("scanner_unified");
    write_file(tmp.path / "Cine" / "movie.mp4");
    write_file(tmp.path / "logos" / "News Live.png");
    write_file(tmp.path / "live.m3u8",
               "#EXTM3U\n"
               "#EXTINF:-1 tvg-logo=\"https://remote.example/logo.png\",News Live\n"
               "https://stream.example/news.m3u8\n");
    write_file(tmp.path / "playlists" / "extra.m3u",
               "http://stream.example/retro.ts\n");

    ScanResult res = scan_channels_directory(tmp.path.string());
    EXPECT_EQ(res.local_channel_count, 1);
    EXPECT_EQ(res.stream_channel_count, 2);
    EXPECT_EQ(res.channels.size(), size_t{3});

    EXPECT_EQ(res.channels[0].number, 1);
    EXPECT_TRUE(res.channels[0].source_type == ChannelSourceType::Local);

    EXPECT_EQ(res.channels[1].number, 2);
    EXPECT_TRUE(res.channels[1].source_type == ChannelSourceType::Stream);
    EXPECT_EQ(res.channels[1].name, std::string("News Live"));
    // Remote tvg-logo ignored, local fallback in channels/logos/News Live.png resolved!
    EXPECT_TRUE(res.channels[1].logo_path.find("News Live.png") != std::string::npos);

    EXPECT_EQ(res.channels[2].number, 3);
    EXPECT_TRUE(res.channels[2].source_type == ChannelSourceType::Stream);
    EXPECT_EQ(res.channels[2].name, std::string("retro"));
}

TEST_CASE(scanner_handles_missing_directory) {
    ScanResult res = scan_channels_directory("/nonexistent/localtv/path/xyz");
    EXPECT_TRUE(res.channels.empty());
    EXPECT_FALSE(res.warnings.empty());
}
