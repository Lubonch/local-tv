#pragma once

#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace localtv {

enum class ChannelSourceType {
    Local,
    Stream
};

struct Channel {
    std::string id;
    int number = 0;  // 1-based sequential channel number (CANAL 01..)
    std::string name;
    ChannelSourceType source_type = ChannelSourceType::Local;
    std::string logo_path;  // Strictly local PNG file path, empty if unavailable
    std::vector<std::string> videos;  // Local video paths (for Local channels)
    std::string stream_url;           // Stream URL (for Stream channels)
    std::string group_title;          // Optional M3U group-title
};

inline std::string format_channel_number(int number) {
    std::ostringstream oss;
    oss << std::setw(2) << std::setfill('0') << (number > 0 ? number : 0);
    return oss.str();
}

// Natural case-insensitive comparison ("2 - A" < "10 - B").
bool natural_less(const std::string& a, const std::string& b);

// Strips path and extension for display of a local video filename.
std::string display_title_from_path(const std::string& path);

}  // namespace localtv
