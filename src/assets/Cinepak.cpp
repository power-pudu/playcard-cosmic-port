#include "assets/Cinepak.h"

#include <algorithm>

namespace cosmic::assets {

namespace {
uint32_t rb16(const uint8_t* p) { return (uint32_t(p[0]) << 8) | p[1]; }
uint32_t rb24(const uint8_t* p) { return (uint32_t(p[0]) << 16) | (uint32_t(p[1]) << 8) | p[2]; }
uint32_t rb32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
uint8_t clip(int v) { return uint8_t(std::clamp(v, 0, 255)); }
} // namespace

CinepakDecoder::CinepakDecoder(int width, int height)
    : width_(width), height_(height), pixels_(size_t(width) * height, 0xff000000u) {}

void CinepakDecoder::Put(int x, int y, uint8_t yy, int8_t u, int8_t v) {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
    int r = yy + v * 2;
    int g = yy - u / 2 - v;
    int b = yy + u * 2;
    pixels_[size_t(y) * width_ + x] = uint32_t(clip(r)) | (uint32_t(clip(g)) << 8) | (uint32_t(clip(b)) << 16) | 0xff000000u;
}

void CinepakDecoder::DecodeCodebook(Codebook& cb, uint8_t id, const uint8_t* p, const uint8_t* end) {
    const int n = (id & 0x04) ? 4 : 6;
    uint32_t flag = 0, mask = 0;
    for (int i = 0; i < 256; ++i) {
        if ((id & 0x01) && !(mask >>= 1)) {
            if (p + 4 > end) break;
            flag = rb32(p);
            p += 4;
            mask = 0x80000000u;
        }
        if (!(id & 0x01) || (flag & mask)) {
            if (p + n > end) break;
            Entry& e = cb[i];
            for (int k = 0; k < 4; ++k) e.y[k] = p[k];
            e.u = n == 6 ? int8_t(p[4]) : 0;
            e.v = n == 6 ? int8_t(p[5]) : 0;
            p += n;
        }
    }
}

void CinepakDecoder::DecodeVectors(Strip& s, uint8_t id, const uint8_t* p, const uint8_t* end, int x1, int y1, int x2, int y2) {
    uint32_t flag = 0, mask = 0;
    for (int y = y1; y < y2; y += 4) {
        for (int x = x1; x < x2; x += 4) {
            if ((id & 0x01) && !(mask >>= 1)) {
                if (p + 4 > end) return;
                flag = rb32(p);
                p += 4;
                mask = 0x80000000u;
            }
            if ((id & 0x01) && !(flag & mask)) continue; // inter frame: block unchanged
            if (!(id & 0x02) && !(mask >>= 1)) {
                if (p + 4 > end) return;
                flag = rb32(p);
                p += 4;
                mask = 0x80000000u;
            }
            if ((id & 0x02) || (~flag & mask)) {
                if (p >= end) return;
                const Entry& e = s.v1[*p++];
                for (int dy = 0; dy < 4; ++dy)
                    for (int dx = 0; dx < 4; ++dx)
                        Put(x + dx, y + dy, e.y[(dy >> 1) * 2 + (dx >> 1)], e.u, e.v);
            } else {
                if (p + 4 > end) return;
                for (int q = 0; q < 4; ++q) {
                    const Entry& e = s.v4[p[q]];
                    int bx = x + (q & 1) * 2, by = y + (q >> 1) * 2;
                    Put(bx, by, e.y[0], e.u, e.v);
                    Put(bx + 1, by, e.y[1], e.u, e.v);
                    Put(bx, by + 1, e.y[2], e.u, e.v);
                    Put(bx + 1, by + 1, e.y[3], e.u, e.v);
                }
                p += 4;
            }
        }
    }
}

bool CinepakDecoder::Decode(std::span<const uint8_t> frame) {
    if (frame.size() < 10) return false;
    const uint8_t* p = frame.data();
    const uint8_t* end = p + frame.size();
    uint8_t frameFlags = p[0];
    int numStrips = int(rb16(p + 8));
    p += 10;
    if (int(strips_.size()) < numStrips) strips_.resize(numStrips);
    int y0 = 0;
    for (int i = 0; i < numStrips; ++i) {
        if (p + 12 > end) return false;
        uint32_t stripSize = rb24(p + 1);
        int sy1 = int(rb16(p + 4)), sx1 = int(rb16(p + 6));
        int sy2 = int(rb16(p + 8)), sx2 = int(rb16(p + 10));
        if (sy1 == 0) { sy1 = y0; sy2 = y0 + int(rb16(p + 8)); }
        if (stripSize < 12 || p + stripSize > end) stripSize = uint32_t(end - p);
        if (i > 0 && !(frameFlags & 0x01)) strips_[i] = strips_[i - 1];
        const uint8_t* sp = p + 12;
        const uint8_t* se = p + stripSize;
        while (sp + 4 <= se) {
            uint8_t cid = sp[0];
            uint32_t csize = rb24(sp + 1);
            if (csize < 4 || sp + csize > se) csize = uint32_t(se - sp);
            const uint8_t* cp = sp + 4;
            const uint8_t* ce = sp + csize;
            switch (cid) {
            case 0x20: case 0x21: case 0x24: case 0x25: DecodeCodebook(strips_[i].v4, cid, cp, ce); break;
            case 0x22: case 0x23: case 0x26: case 0x27: DecodeCodebook(strips_[i].v1, cid, cp, ce); break;
            case 0x30: case 0x31: case 0x32: DecodeVectors(strips_[i], cid, cp, ce, sx1, sy1, sx2, sy2); break;
            default: break;
            }
            sp += csize;
        }
        y0 = sy2;
        p += stripSize;
    }
    return true;
}

} // namespace cosmic::assets
