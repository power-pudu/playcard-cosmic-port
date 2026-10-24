#include "audio/Mixer.h"

#include "core/Log.h"

#include <algorithm>
#include <cmath>

namespace cosmic::audio {

bool Mixer::Init() {
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kRate};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &Mixer::Callback, this);
    if (!stream_) {
        LOG_WARN("audio disabled: %s", SDL_GetError());
        return false;
    }
    SDL_ResumeAudioStreamDevice(stream_);
    return true;
}

void Mixer::Shutdown() {
    if (stream_) SDL_DestroyAudioStream(stream_);
    stream_ = nullptr;
}

void Mixer::Load(int slot, const assets::Pcm& pcm, Bus bus) {
    if (slot < 0 || slot >= kSlots || pcm.samples.empty()) return;
    auto clip = std::make_shared<Clip>();
    const size_t inFrames = pcm.samples.size() / pcm.channels;
    const double step = double(pcm.sampleRate) / kRate;
    const size_t outFrames = size_t(double(inFrames) / step);
    clip->stereo.resize(outFrames * 2);
    for (size_t i = 0; i < outFrames; ++i) {
        double src = i * step;
        size_t i0 = size_t(src);
        size_t i1 = std::min(i0 + 1, inFrames - 1);
        float t = float(src - double(i0));
        for (int c = 0; c < 2; ++c) {
            int ch = std::min(c, pcm.channels - 1);
            float a = pcm.samples[i0 * pcm.channels + ch] / 32768.f;
            float b = pcm.samples[i1 * pcm.channels + ch] / 32768.f;
            clip->stereo[i * 2 + c] = a + (b - a) * t;
        }
    }
    std::lock_guard lock(mutex_);
    voices_[slot] = Voice{std::move(clip), 0, false, false, 1.f, bus};
}

void Mixer::Duplicate(int from, int to) {
    std::lock_guard lock(mutex_);
    if (from < 0 || from >= kSlots || to < 0 || to >= kSlots) return;
    voices_[to] = Voice{voices_[from].clip, 0, false, false, voices_[from].gain, voices_[from].bus};
}

bool Mixer::IsLoaded(int slot) const {
    std::lock_guard lock(mutex_);
    return slot >= 0 && slot < kSlots && voices_[slot].clip;
}

void Mixer::Play(int slot, bool loop) {
    std::lock_guard lock(mutex_);
    if (slot < 0 || slot >= kSlots || !voices_[slot].clip) return;
    auto& v = voices_[slot];
    v.pos = 0;
    v.loop = loop;
    v.playing = true;
}

void Mixer::PlayIfIdle(int slot, bool loop) {
    std::lock_guard lock(mutex_);
    if (slot < 0 || slot >= kSlots || !voices_[slot].clip) return;
    auto& v = voices_[slot];
    if (v.playing) return;
    v.pos = 0;
    v.loop = loop;
    v.playing = true;
}

void Mixer::Stop(int slot) {
    std::lock_guard lock(mutex_);
    if (slot < 0 || slot >= kSlots) return;
    voices_[slot].playing = false;
    voices_[slot].pos = 0;
}

void Mixer::StopAll() {
    std::lock_guard lock(mutex_);
    for (auto& v : voices_) { v.playing = false; v.pos = 0; }
}

bool Mixer::IsPlaying(int slot) const {
    std::lock_guard lock(mutex_);
    return slot >= 0 && slot < kSlots && voices_[slot].playing;
}

void Mixer::SetSlotGain(int slot, float gain) {
    std::lock_guard lock(mutex_);
    // The original clamped to [0.1, 1] and converted to DirectSound hundredths of dB.
    if (slot >= 0 && slot < kSlots) voices_[slot].gain = std::clamp(gain, 0.1f, 1.f);
}

void Mixer::SetVolumes(float master, float music, float sfx) {
    std::lock_guard lock(mutex_);
    // Perceptual (squared) taper so the sliders feel linear.
    master_ = master * master;
    music_ = music * music;
    sfx_ = sfx * sfx;
}

void Mixer::SetPaused(bool paused) {
    if (!stream_) return;
    if (paused) SDL_PauseAudioStreamDevice(stream_);
    else SDL_ResumeAudioStreamDevice(stream_);
}

void SDLCALL Mixer::Callback(void* user, SDL_AudioStream* stream, int additional, int) {
    auto* self = static_cast<Mixer*>(user);
    int frames = additional / int(sizeof(float) * 2);
    if (frames <= 0) return;
    self->scratch_.assign(size_t(frames) * 2, 0.f);
    self->Mix(self->scratch_.data(), frames);
    SDL_PutAudioStreamData(stream, self->scratch_.data(), frames * int(sizeof(float) * 2));
}

void Mixer::Mix(float* out, int frames) {
    std::lock_guard lock(mutex_);
    for (auto& v : voices_) {
        if (!v.playing || !v.clip) continue;
        const auto& s = v.clip->stereo;
        const size_t len = s.size() / 2;
        const float g = v.gain * master_ * (v.bus == Bus::Music ? music_ : sfx_);
        for (int i = 0; i < frames; ++i) {
            if (v.pos >= len) {
                if (!v.loop) { v.playing = false; v.pos = 0; break; }
                v.pos = 0;
            }
            out[i * 2] += s[v.pos * 2] * g;
            out[i * 2 + 1] += s[v.pos * 2 + 1] * g;
            ++v.pos;
        }
    }
    for (int i = 0; i < frames * 2; ++i) out[i] = std::clamp(out[i], -1.f, 1.f);
}

} // namespace cosmic::audio
