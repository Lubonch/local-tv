#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace localtv {

struct RgbaImage {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;  // RGBA8888, size = width * height * 4
};

// Loads a strictly local PNG file into RGBA8888 pixels.
// Returns std::nullopt on missing, corrupt, non-PNG, or oversized (>2048px) files.
std::optional<RgbaImage> load_png_rgba(const std::string& path);

}  // namespace localtv
