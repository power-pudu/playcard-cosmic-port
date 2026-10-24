#include "assets/Avi.h"

#include <cstring>

namespace cosmic::assets {

namespace {
uint32_t rd32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }

void Walk(std::span<const uint8_t> d, size_t begin, size_t end, AviVideo& out, bool inMovi) {
    size_t pos = begin;
    while (pos + 8 <= end) {
        const uint8_t* c = d.data() + pos;
        uint32_t len = rd32(c + 4);
        size_t body = pos + 8;
        if (body + len > end) len = uint32_t(end - body);
        if (std::memcmp(c, "LIST", 4) == 0 && len >= 4) {
            bool movi = std::memcmp(c + 8, "movi", 4) == 0;
            Walk(d, body + 4, body + len, out, inMovi || movi);
        } else if (std::memcmp(c, "avih", 4) == 0 && len >= 40) {
            out.usPerFrame = rd32(c + 8);
            out.width = int(rd32(c + 8 + 32));
            out.height = int(rd32(c + 8 + 36));
        } else if (std::memcmp(c, "strh", 4) == 0 && len >= 8 && std::memcmp(c + 8, "vids", 4) == 0) {
            std::memcpy(out.fourcc, c + 12, 4);
        } else if (inMovi && (c[2] == 'd') && (c[3] == 'c' || c[3] == 'b')) {
            out.frames.push_back(d.subspan(body, len));
        }
        pos = body + len + (len & 1);
    }
}
} // namespace

bool ParseAvi(std::span<const uint8_t> d, AviVideo& out, std::string* error) {
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "AVI ", 4) != 0) {
        if (error) *error = "not an AVI file";
        return false;
    }
    out = {};
    Walk(d, 12, d.size(), out, false);
    if (out.frames.empty() || out.width <= 0 || out.height <= 0) {
        if (error) *error = "no video frames";
        return false;
    }
    return true;
}

} // namespace cosmic::assets
