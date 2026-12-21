#include "m3u_parser.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace localtv {
namespace {

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool starts_with_icase(const std::string& str, const std::string& prefix) {
    if (str.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(str[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
}

bool is_remote_url(const std::string& value) {
    const std::string t = trim(value);
    return starts_with_icase(t, "http://") ||
           starts_with_icase(t, "https://") ||
           starts_with_icase(t, "ftp://") ||
           starts_with_icase(t, "//");
}

bool is_supported_stream_url(const std::string& value) {
    const std::string t = trim(value);
    if (t.empty() || t[0] == '#') return false;
    return starts_with_icase(t, "http://") ||
           starts_with_icase(t, "https://") ||
           starts_with_icase(t, "rtsp://") ||
           starts_with_icase(t, "rtmp://") ||
           starts_with_icase(t, "rtmps://") ||
           starts_with_icase(t, "udp://") ||
           starts_with_icase(t, "rtp://") ||
           starts_with_icase(t, "mms://") ||
           starts_with_icase(t, "mmsh://");
}

std::string extract_attribute(const std::string& header, const std::string& attr_name) {
    // Search for attr_name="value" or attr_name='value' (case-insensitive key)
    const std::string lower_header = to_lower(header);
    const std::string needle = to_lower(attr_name) + "=";
    size_t pos = 0;
    while ((pos = lower_header.find(needle, pos)) != std::string::npos) {
        if (pos > 0 && !std::isspace(static_cast<unsigned char>(header[pos - 1])) &&
            header[pos - 1] != ',') {
            pos += needle.size();
            continue;
        }
        size_t val_start = pos + needle.size();
        if (val_start >= header.size()) break;
        const char quote = header[val_start];
        if (quote == '"' || quote == '\'') {
            ++val_start;
            size_t val_end = header.find(quote, val_start);
            if (val_end != std::string::npos) {
                return trim(header.substr(val_start, val_end - val_start));
            }
        } else {
            size_t val_end = val_start;
            while (val_end < header.size() &&
                   !std::isspace(static_cast<unsigned char>(header[val_end])) &&
                   header[val_end] != ',') {
                ++val_end;
            }
            return trim(header.substr(val_start, val_end - val_start));
        }
        pos = val_start;
    }
    return "";
}

std::string extract_extinf_title(const std::string& line) {
    // Find comma outside of quoted attribute values
    bool in_double = false;
    bool in_single = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"' && !in_single) {
            in_double = !in_double;
        } else if (c == '\'' && !in_double) {
            in_single = !in_single;
        } else if (c == ',' && !in_double && !in_single) {
            return trim(line.substr(i + 1));
        }
    }
    return "";
}

std::string derive_name_from_url(const std::string& url, int index, const std::string& source_label) {
    std::string clean = url;
    size_t q = clean.find_first_of("?#");
    if (q != std::string::npos) {
        clean = clean.substr(0, q);
    }
    while (!clean.empty() && clean.back() == '/') {
        clean.pop_back();
    }
    size_t slash = clean.rfind('/');
    if (slash != std::string::npos && slash + 1 < clean.size()) {
        std::string tail = clean.substr(slash + 1);
        std::string lower_tail = to_lower(tail);
        if (lower_tail != "index.m3u8" && lower_tail != "playlist.m3u8" &&
            lower_tail != "master.m3u8" && lower_tail != "live" && !tail.empty()) {
            size_t dot = tail.rfind('.');
            if (dot != std::string::npos && dot > 0) {
                tail = tail.substr(0, dot);
            }
            if (!tail.empty()) {
                return tail;
            }
        }
    }
    if (!source_label.empty()) {
        return source_label + " " + std::to_string(index);
    }
    return "Stream " + std::to_string(index);
}

bool is_existing_regular_file(const std::filesystem::path& p) {
    std::error_code ec;
    return std::filesystem::exists(p, ec) && !ec && std::filesystem::is_regular_file(p, ec) && !ec;
}

std::string sanitize_filename(const std::string& name) {
    std::string out;
    out.reserve(name.size());
    for (unsigned char c : name) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == ' ') {
            out.push_back(static_cast<char>(c));
        }
    }
    return trim(out);
}

}  // namespace

std::string resolve_local_logo_for_stream(const std::string& tvg_logo_attr,
                                          const std::string& channel_name,
                                          const std::string& m3u_dir,
                                          const std::string& channels_root) {
    namespace fs = std::filesystem;

    // 1. Check tvg-logo ONLY if it is a local path (never download remote HTTP/HTTPS URLs).
    std::string trimmed_attr = trim(tvg_logo_attr);
    if (!trimmed_attr.empty() && !is_remote_url(trimmed_attr)) {
        if (starts_with_icase(trimmed_attr, "file://")) {
            trimmed_attr = trimmed_attr.substr(7);
        }
        fs::path candidate(trimmed_attr);
        if (candidate.is_absolute()) {
            if (is_existing_regular_file(candidate)) {
                return candidate.lexically_normal().string();
            }
        } else {
            if (!m3u_dir.empty()) {
                fs::path rel_m3u = fs::path(m3u_dir) / candidate;
                if (is_existing_regular_file(rel_m3u)) {
                    return rel_m3u.lexically_normal().string();
                }
            }
            if (!channels_root.empty()) {
                fs::path rel_root = fs::path(channels_root) / candidate;
                if (is_existing_regular_file(rel_root)) {
                    return rel_root.lexically_normal().string();
                }
                fs::path rel_logos = fs::path(channels_root) / "logos" / candidate;
                if (is_existing_regular_file(rel_logos)) {
                    return rel_logos.lexically_normal().string();
                }
            }
        }
    }

    // 2. Fallback: look for a local PNG matching channel name in <channels_root>/logos/
    if (!channels_root.empty() && !channel_name.empty()) {
        fs::path logos_dir = fs::path(channels_root) / "logos";
        std::error_code ec;
        if (fs::exists(logos_dir, ec) && fs::is_directory(logos_dir, ec)) {
            const std::string target_exact = to_lower(channel_name) + ".png";
            const std::string target_sanitized = to_lower(sanitize_filename(channel_name)) + ".png";
            for (const auto& entry : fs::directory_iterator(logos_dir, ec)) {
                if (ec) break;
                if (!entry.is_regular_file(ec)) continue;
                const std::string fname = to_lower(entry.path().filename().string());
                if (fname == target_exact || (!target_sanitized.empty() && fname == target_sanitized)) {
                    return entry.path().lexically_normal().string();
                }
            }
        }
    }

    return "";
}

std::vector<Channel> parse_m3u_content(const std::string& content,
                                       const std::string& m3u_dir,
                                       const std::string& channels_root,
                                       const std::string& source_label) {
    std::vector<Channel> channels;
    std::istringstream iss(content);
    std::string line;

    bool has_pending_extinf = false;
    std::string pending_title;
    std::string pending_tvg_name;
    std::string pending_tvg_logo;
    std::string pending_group;
    int entry_counter = 0;

    bool first_line = true;
    while (std::getline(iss, line)) {
        if (first_line) {
            first_line = false;
            // Strip UTF-8 BOM if present
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::string t = trim(line);
        if (t.empty()) {
            continue;
        }

        if (starts_with_icase(t, "#EXTINF:")) {
            has_pending_extinf = true;
            pending_title = extract_extinf_title(t);
            pending_tvg_name = extract_attribute(t, "tvg-name");
            pending_tvg_logo = extract_attribute(t, "tvg-logo");
            pending_group = extract_attribute(t, "group-title");
            continue;
        }

        if (t[0] == '#') {
            // Other directives (#EXTM3U, #EXTVLCOPT, #KODIPROP, comments)
            continue;
        }

        if (!is_supported_stream_url(t)) {
            // Malformed line or unsupported scheme: reset pending EXTINF and skip safely
            has_pending_extinf = false;
            pending_title.clear();
            pending_tvg_name.clear();
            pending_tvg_logo.clear();
            pending_group.clear();
            continue;
        }

        ++entry_counter;
        Channel ch;
        ch.source_type = ChannelSourceType::Stream;
        ch.stream_url = t;

        if (has_pending_extinf) {
            if (!pending_title.empty()) {
                ch.name = pending_title;
            } else if (!pending_tvg_name.empty()) {
                ch.name = pending_tvg_name;
            } else {
                ch.name = derive_name_from_url(t, entry_counter, source_label);
            }
            ch.group_title = pending_group;
            ch.logo_path = resolve_local_logo_for_stream(
                pending_tvg_logo, ch.name, m3u_dir, channels_root);
        } else {
            ch.name = derive_name_from_url(t, entry_counter, source_label);
            ch.logo_path = resolve_local_logo_for_stream("", ch.name, m3u_dir, channels_root);
        }

        ch.id = "stream:" + (source_label.empty() ? "m3u" : source_label) + ":" +
                std::to_string(entry_counter);
        channels.push_back(std::move(ch));

        has_pending_extinf = false;
        pending_title.clear();
        pending_tvg_name.clear();
        pending_tvg_logo.clear();
        pending_group.clear();
    }

    return channels;
}

std::vector<Channel> parse_m3u_file(const std::string& file_path,
                                    const std::string& channels_root) {
    std::ifstream ifs(file_path);
    if (!ifs.is_open()) {
        return {};
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();

    std::filesystem::path p(file_path);
    const std::string m3u_dir = p.parent_path().string();
    const std::string label = p.stem().string();
    return parse_m3u_content(oss.str(), m3u_dir, channels_root, label);
}

}  // namespace localtv
