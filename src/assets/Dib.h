#pragma once
// Decoder for the packed DIBs stored as RT_BITMAP resources (BITMAPINFOHEADER +
// palette + bottom-up pixel rows). COSMIC.EXE uses 4-, 8- and 24-bit images.
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace cosmic::assets {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> rgba; // 0xAABBGGRR in memory order R,G,B,A (SDL_PIXELFORMAT_ABGR8888 on little endian)

    uint32_t At(int x, int y) const { return rgba[size_t(y) * width + x]; }
};

std::optional<Image> DecodeDib(std::span<const uint8_t> packedDib);
std::optional<Image> DecodeBmpFile(std::span<const uint8_t> fileWithHeader);
void ApplyCornerColorKey(Image& img);
// Makes pixels matching `rgb` (0xRRGGBB) transparent. Matching happens after
// RGB565 quantisation, like DirectDraw's colour key on the 16-bit surfaces the
// original preferred, so near-identical shades of the key vanish too.
void ApplyColorKey(Image& img, uint32_t rgb);
// The per-resource policy recovered from COSMIC.EXE's DDSetColorKey calls
// (FUN_0040D218): no key, the top-left pixel, or explicit RGB(255,0,235).
void ApplyOriginalColorKey(Image& img, int resourceId);

// Re-wraps a packed DIB as a .bmp file (adds BITMAPFILEHEADER) — used by the extractor.
std::vector<uint8_t> WrapDibAsBmpFile(std::span<const uint8_t> packedDib);

} // namespace cosmic::assets
