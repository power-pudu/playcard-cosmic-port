#pragma once
// RIFF/WAVE parser for the "WAVE" resources (PCM 8/16-bit, mono/stereo, 22.05/44.1 kHz).
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace cosmic::assets {

struct Pcm {
    int sampleRate = 0;
    int channels = 0;
    std::vector<int16_t> samples; // interleaved, converted to signed 16-bit
    double Seconds() const { return channels && sampleRate ? double(samples.size()) / channels / sampleRate : 0.0; }
};

std::optional<Pcm> DecodeWav(std::span<const uint8_t> riff);

} // namespace cosmic::assets
