#pragma once
// Minimal AVI (RIFF) demuxer: enough to pull the video chunks out of INTRO.AVI,
// which the original played through AVIFIL32/DrawDib (FUN_00401733).
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace cosmic::assets {

struct AviVideo {
    uint32_t usPerFrame = 0;
    int width = 0;
    int height = 0;
    char fourcc[5] = {};
    std::vector<std::span<const uint8_t>> frames; // views into the owning buffer
};

// `file` must outlive the returned spans.
bool ParseAvi(std::span<const uint8_t> file, AviVideo& out, std::string* error = nullptr);

} // namespace cosmic::assets
