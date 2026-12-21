#pragma once

#include "channel.hpp"

#include <string>
#include <vector>

namespace localtv {

// Resolves a strictly local logo PNG path for an M3U entry.
// Any HTTP/HTTPS/remote URL is explicitly ignored (returns empty string unless
// a local fallback exists in <channels_root>/logos/<channel_name>.png).
std::string resolve_local_logo_for_stream(const std::string& tvg_logo_attr,
                                          const std::string& channel_name,
                                          const std::string& m3u_dir,
                                          const std::string& channels_root);

// Parses M3U / M3U8 text content into Stream channels.
std::vector<Channel> parse_m3u_content(const std::string& content,
                                       const std::string& m3u_dir = "",
                                       const std::string& channels_root = "",
                                       const std::string& source_label = "");

// Reads and parses an M3U / M3U8 file from disk. Returns empty vector on read error.
std::vector<Channel> parse_m3u_file(const std::string& file_path,
                                    const std::string& channels_root = "");

}  // namespace localtv
