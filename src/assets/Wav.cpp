#include "assets/Wav.h"

#include <cstring>

namespace cosmic::assets {

std::optional<Pcm> DecodeWav(std::span<const uint8_t> d) {
    auto rd16 = [&](size_t o) { return uint16_t(d[o] | (d[o + 1] << 8)); };
    auto rd32 = [&](size_t o) { return uint32_t(d[o]) | (uint32_t(d[o + 1]) << 8) | (uint32_t(d[o + 2]) << 16) | (uint32_t(d[o + 3]) << 24); };
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0)
        return std::nullopt;
    Pcm pcm;
    int bits = 0, format = 0;
    size_t pos = 12;
    const uint8_t* data = nullptr;
    size_t dataLen = 0;
    while (pos + 8 <= d.size()) {
        uint32_t len = rd32(pos + 4);
        size_t body = pos + 8;
        if (std::memcmp(&d[pos], "fmt ", 4) == 0 && body + 16 <= d.size()) {
            format = rd16(body);
            pcm.channels = rd16(body + 2);
            pcm.sampleRate = int(rd32(body + 4));
            bits = rd16(body + 14);
        } else if (std::memcmp(&d[pos], "data", 4) == 0) {
            data = d.data() + body;
            dataLen = std::min<size_t>(len, d.size() - body);
        }
        pos = body + len + (len & 1);
    }
    if (format != 1 || !data || pcm.channels < 1 || pcm.channels > 2 || pcm.sampleRate <= 0) return std::nullopt;
    if (bits == 16) {
        pcm.samples.resize(dataLen / 2);
        for (size_t i = 0; i < pcm.samples.size(); ++i)
            pcm.samples[i] = int16_t(data[i * 2] | (data[i * 2 + 1] << 8));
    } else if (bits == 8) {
        pcm.samples.resize(dataLen);
        for (size_t i = 0; i < dataLen; ++i) pcm.samples[i] = int16_t((int(data[i]) - 128) << 8);
    } else {
        return std::nullopt;
    }
    return pcm;
}

} // namespace cosmic::assets
