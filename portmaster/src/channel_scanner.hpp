#pragma once

#include "channel.hpp"

#include <string>
#include <vector>

namespace localtv {

struct ScanResult {
    std::vector<Channel> channels;
    int local_channel_count = 0;
    int stream_channel_count = 0;
    int skipped_empty_folders = 0;
    std::vector<std::string> warnings;
};

bool is_supported_video_extension(const std::string& path_or_name);

// Scans channels_root for:
// 1. Immediate subfolders (1 subfolder = 1 local channel, recursive video scan, optional logo.png)
// 2. .m3u / .m3u8 files in channels_root and channels_root/playlists/
// Unifies them into a deterministic lineup numbered CANAL 01..NN.
ScanResult scan_channels_directory(const std::string& channels_root);

}  // namespace localtv
