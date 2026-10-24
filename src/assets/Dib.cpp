#include "assets/Dib.h"

#include <cstring>

namespace cosmic::assets {

namespace {
uint16_t rd16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t rd32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
uint32_t pack(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return uint32_t(r) | (uint32_t(g) << 8) | (uint32_t(b) << 16) | (uint32_t(a) << 24);
}
} // namespace

std::optional<Image> DecodeDib(std::span<const uint8_t> d) {
    if (d.size() < 40) return std::nullopt;
    const uint8_t* p = d.data();
    uint32_t hdrSize = rd32(p);
    if (hdrSize < 40 || hdrSize > d.size()) return std::nullopt;
    int32_t w = int32_t(rd32(p + 4));
    int32_t h = int32_t(rd32(p + 8));
    uint16_t bpp = rd16(p + 14);
    uint32_t comp = rd32(p + 16);
    uint32_t clrUsed = rd32(p + 32);
    if (w <= 0 || h == 0 || comp != 0) return std::nullopt; // BI_RGB only (all Cosmic resources)
    bool topDown = h < 0;
    if (topDown) h = -h;

    uint32_t palCount = 0;
    if (bpp <= 8) palCount = clrUsed ? clrUsed : (1u << bpp);
    size_t palOff = hdrSize;
    size_t pixOff = palOff + size_t(palCount) * 4;
    size_t stride = ((size_t(w) * bpp + 31) / 32) * 4;
    if (pixOff + stride * size_t(h) > d.size()) return std::nullopt;

    uint32_t pal[256] = {};
    for (uint32_t i = 0; i < palCount && i < 256; ++i) {
        const uint8_t* q = p + palOff + i * 4;
        pal[i] = pack(q[2], q[1], q[0]);
    }

    Image img;
    img.width = w;
    img.height = h;
    img.rgba.resize(size_t(w) * h);
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = p + pixOff + stride * size_t(topDown ? y : (h - 1 - y));
        uint32_t* out = img.rgba.data() + size_t(y) * w;
        switch (bpp) {
        case 4:
            for (int x = 0; x < w; ++x) out[x] = pal[(row[x >> 1] >> ((x & 1) ? 0 : 4)) & 0xf];
            break;
        case 8:
            for (int x = 0; x < w; ++x) out[x] = pal[row[x]];
            break;
        case 24:
            for (int x = 0; x < w; ++x) out[x] = pack(row[x * 3 + 2], row[x * 3 + 1], row[x * 3]);
            break;
        case 32:
            for (int x = 0; x < w; ++x) out[x] = pack(row[x * 4 + 2], row[x * 4 + 1], row[x * 4]);
            break;
        default:
            return std::nullopt;
        }
    }
    return img;
}

std::optional<Image> DecodeBmpFile(std::span<const uint8_t> f) {
    if (f.size() < 14 + 40 || f[0] != 'B' || f[1] != 'M') return std::nullopt;
    return DecodeDib(f.subspan(14));
}

namespace {
uint32_t To565(uint32_t px) { // px in memory order R,G,B,A
    return ((px & 0xf8u) << 8) | ((px >> 5) & 0x7e0u) | ((px >> 19) & 0x1fu);
}
} // namespace

void ApplyColorKey(Image& img, uint32_t rgb) {
    const uint32_t keyPx = ((rgb >> 16) & 0xff) | (rgb & 0xff00) | ((rgb & 0xff) << 16);
    const uint32_t key = To565(keyPx);
    for (auto& px : img.rgba)
        if (To565(px) == key) px = 0;
}

void ApplyCornerColorKey(Image& img) {
    if (img.rgba.empty()) return;
    const uint32_t c = img.rgba[0];
    ApplyColorKey(img, ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff));
}

void ApplyOriginalColorKey(Image& img, int id) {
    // Never keyed: full-screen backdrops, the landing animation and the boss beams.
    if ((id >= 193 && id <= 200) || (id >= 447 && id <= 547) || (id >= 425 && id <= 429) || id == 114 || id == 583)
        return;
    // Explicit pink key for sprites whose top-left pixel is not background
    // (map cursor, wormhole-key pickup, station turrets, open station).
    if (id == 177 || (id >= 384 && id <= 392) || (id >= 401 && id <= 404)) ApplyColorKey(img, 0xff00eb);
    else ApplyCornerColorKey(img);
}

std::vector<uint8_t> WrapDibAsBmpFile(std::span<const uint8_t> dib) {
    std::vector<uint8_t> out(14 + dib.size());
    uint32_t hdrSize = rd32(dib.data());
    uint16_t bpp = rd16(dib.data() + 14);
    uint32_t clrUsed = rd32(dib.data() + 32);
    uint32_t pal = bpp <= 8 ? (clrUsed ? clrUsed : (1u << bpp)) : 0;
    uint32_t fileSize = uint32_t(out.size());
    uint32_t offBits = 14 + hdrSize + pal * 4;
    out[0] = 'B'; out[1] = 'M';
    std::memcpy(&out[2], &fileSize, 4);
    std::memset(&out[6], 0, 4);
    std::memcpy(&out[10], &offBits, 4);
    std::memcpy(&out[14], dib.data(), dib.size());
    return out;
}

} // namespace cosmic::assets
