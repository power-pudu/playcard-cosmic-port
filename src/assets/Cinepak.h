#pragma once
// Clean-room Cinepak ("cvid") decoder producing RGBA frames. Replaces the
// VfW/DrawDib codec path the original used for INTRO.AVI.
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace cosmic::assets {

class CinepakDecoder {
public:
    CinepakDecoder(int width, int height);
    // Decodes one compressed frame on top of the previous one (inter frames
    // only update changed blocks). Returns false on malformed input.
    bool Decode(std::span<const uint8_t> frame);
    const std::vector<uint32_t>& Pixels() const { return pixels_; }
    int Width() const { return width_; }
    int Height() const { return height_; }

private:
    struct Entry { uint8_t y[4]; int8_t u, v; };
    using Codebook = std::array<Entry, 256>;
    struct Strip { Codebook v1{}, v4{}; };

    void DecodeCodebook(Codebook& cb, uint8_t id, const uint8_t* p, const uint8_t* end);
    void DecodeVectors(Strip& s, uint8_t id, const uint8_t* p, const uint8_t* end, int x1, int y1, int x2, int y2);
    void Put(int x, int y, uint8_t yy, int8_t u, int8_t v);

    int width_, height_;
    std::vector<uint32_t> pixels_;
    std::vector<Strip> strips_;
};

} // namespace cosmic::assets
