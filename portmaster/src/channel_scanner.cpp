#include "channel_scanner.hpp"
#include "m3u_parser.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>

namespace localtv {
namespace {

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool is_m3u_extension(const std::string& filename) {
    const std::string lower = to_lower(filename);
    auto ends_with = [&](const char* ext) {
        const std::string e(ext);
        return lower.size() >= e.size() &&
               lower.compare(lower.size() - e.size(), e.size(), e) == 0;
    };
    return ends_with(".m3u") || ends_with(".m3u8");
}

bool is_reserved_subdir(const std::string& dir_name) {
    const std::string lower = to_lower(dir_name);
    return lower == "playlists" || lower == "logos" || (!dir_name.empty() && dir_name[0] == '.');
}

void collect_videos_recursive(const std::filesystem::path& dir,
                              std::vector<std::string>& out_videos,
                              std::vector<std::string>& warnings) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    if (ec) {
        warnings.push_back("No se pudo leer el directorio: " + dir.string());
        return;
    }

    for (const auto& entry : it) {
        std::error_code entry_ec;
        const std::string name = entry.path().filename().string();
        if (!name.empty() && name[0] == '.') {
            continue;
        }
        if (entry.is_directory(entry_ec) && !entry_ec) {
            collect_videos_recursive(entry.path(), out_videos, warnings);
        } else if (entry.is_regular_file(entry_ec) && !entry_ec) {
            if (is_supported_video_extension(name)) {
                out_videos.push_back(entry.path().lexically_normal().string());
            }
        }
    }
}

std::string find_channel_logo_png(const std::filesystem::path& channel_dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(channel_dir,
                                                    fs::directory_options::skip_permission_denied,
                                                    ec)) {
        if (ec) break;
        std::error_code f_ec;
        if (!entry.is_regular_file(f_ec) || f_ec) continue;
        if (to_lower(entry.path().filename().string()) == "logo.png") {
            return entry.path().lexically_normal().string();
        }
    }
    return "";
}

}  // namespace

bool natural_less(const std::string& a, const std::string& b) {
    size_t ia = 0;
    size_t ib = 0;
    while (ia < a.size() && ib < b.size()) {
        const bool da = std::isdigit(static_cast<unsigned char>(a[ia])) != 0;
        const bool db = std::isdigit(static_cast<unsigned char>(b[ib])) != 0;
        if (da && db) {
            size_t start_a = ia;
            size_t start_b = ib;
            while (ia < a.size() && std::isdigit(static_cast<unsigned char>(a[ia]))) ++ia;
            while (ib < b.size() && std::isdigit(static_cast<unsigned char>(b[ib]))) ++ib;

            // Compare numeric chunks without leading zeros
            size_t za = start_a;
            size_t zb = start_b;
            while (za < ia && a[za] == '0') ++za;
            while (zb < ib && b[zb] == '0') ++zb;
            const size_t len_a = ia - za;
            const size_t len_b = ib - zb;
            if (len_a != len_b) return len_a < len_b;
            for (size_t k = 0; k < len_a; ++k) {
                if (a[za + k] != b[zb + k]) return a[za + k] < b[zb + k];
            }
            if ((ia - start_a) != (ib - start_b)) {
                return (ia - start_a) < (ib - start_b);
            }
        } else {
            const unsigned char ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a[ia])));
            const unsigned char cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b[ib])));
            if (ca != cb) return ca < cb;
            ++ia;
            ++ib;
        }
    }
    return a.size() < b.size();
}

std::string display_title_from_path(const std::string& path) {
    std::filesystem::path p(path);
    std::string stem = p.stem().string();
    if (stem.empty()) {
        stem = p.filename().string();
    }
    return stem;
}

bool is_supported_video_extension(const std::string& path_or_name) {
    static constexpr std::array<const char*, 11> kVideoExtensions = {
        ".mp4", ".mkv", ".webm", ".avi", ".mov",
        ".m4v", ".flv", ".ts", ".ogv", ".3gp", ".wmv"
    };
    const std::string lower = to_lower(path_or_name);
    for (const char* ext : kVideoExtensions) {
        const std::string e(ext);
        if (lower.size() >= e.size() &&
            lower.compare(lower.size() - e.size(), e.size(), e) == 0) {
            return true;
        }
    }
    return false;
}

ScanResult scan_channels_directory(const std::string& channels_root) {
    namespace fs = std::filesystem;
    ScanResult result;

    if (channels_root.empty()) {
        result.warnings.push_back("Ruta de canales vacía");
        return result;
    }

    fs::path root(channels_root);
    std::error_code ec;
    if (!fs::exists(root, ec) || ec || !fs::is_directory(root, ec) || ec) {
        result.warnings.push_back("El directorio de canales no existe: " + channels_root);
        return result;
    }

    std::vector<fs::path> candidate_dirs;
    std::vector<fs::path> m3u_files;

    fs::directory_iterator root_it(root, fs::directory_options::skip_permission_denied, ec);
    if (ec) {
        result.warnings.push_back("No se pudo abrir el directorio de canales: " + channels_root);
        return result;
    }

    for (const auto& entry : root_it) {
        std::error_code entry_ec;
        const std::string fname = entry.path().filename().string();
        if (entry.is_directory(entry_ec) && !entry_ec) {
            if (to_lower(fname) == "playlists") {
                std::error_code pl_ec;
                fs::directory_iterator pl_it(entry.path(),
                                             fs::directory_options::skip_permission_denied,
                                             pl_ec);
                if (!pl_ec) {
                    for (const auto& pl_entry : pl_it) {
                        std::error_code f_ec;
                        if (pl_entry.is_regular_file(f_ec) && !f_ec &&
                            is_m3u_extension(pl_entry.path().filename().string())) {
                            m3u_files.push_back(pl_entry.path());
                        }
                    }
                }
            } else if (!is_reserved_subdir(fname)) {
                candidate_dirs.push_back(entry.path());
            }
        } else if (entry.is_regular_file(entry_ec) && !entry_ec) {
            if (is_m3u_extension(fname)) {
                m3u_files.push_back(entry.path());
            }
        }
    }

    std::sort(candidate_dirs.begin(), candidate_dirs.end(), [](const fs::path& a, const fs::path& b) {
        return natural_less(a.filename().string(), b.filename().string());
    });

    std::sort(m3u_files.begin(), m3u_files.end(), [&](const fs::path& a, const fs::path& b) {
        std::error_code rel_ec;
        const std::string ra = fs::relative(a, root, rel_ec).generic_string();
        const std::string rb = fs::relative(b, root, rel_ec).generic_string();
        return natural_less(ra.empty() ? a.filename().string() : ra,
                            rb.empty() ? b.filename().string() : rb);
    });

    // 1. Local folder channels
    for (const auto& dir : candidate_dirs) {
        std::vector<std::string> videos;
        collect_videos_recursive(dir, videos, result.warnings);
        if (videos.empty()) {
            ++result.skipped_empty_folders;
            continue;
        }
        std::sort(videos.begin(), videos.end(), natural_less);

        Channel ch;
        ch.name = dir.filename().string();
        ch.id = "local:" + ch.name;
        ch.source_type = ChannelSourceType::Local;
        ch.logo_path = find_channel_logo_png(dir);
        ch.videos = std::move(videos);
        result.channels.push_back(std::move(ch));
        ++result.local_channel_count;
    }

    // 2. M3U / M3U8 streaming channels
    for (const auto& m3u_path : m3u_files) {
        auto parsed = parse_m3u_file(m3u_path.string(), channels_root);
        for (auto& ch : parsed) {
            result.channels.push_back(std::move(ch));
            ++result.stream_channel_count;
        }
    }

    // 3. Assign unified sequential numbers CANAL 01..NN
    for (size_t i = 0; i < result.channels.size(); ++i) {
        result.channels[i].number = static_cast<int>(i + 1);
    }

    return result;
}

}  // namespace localtv
