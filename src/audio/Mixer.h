#pragma once
// Software mixer on top of an SDL3 audio stream. It replaces the original
// DirectSound layer (sound.cpp in the "solar" project), whose model was one
// secondary buffer per numbered slot (0..69):
//   FUN_004121c8 load(resId, slot)   -> Mixer::Load
//   FUN_00412475 play(slot, loop)    -> Mixer::Play       (always restarts)
//   FUN_0041237f play-if-idle        -> Mixer::PlayIfIdle (keeps playing if already)
//   FUN_00412547 stop(slot)          -> Mixer::Stop
//   FUN_00411d17 set volume(slot,v)  -> Mixer::SetSlotGain
//   FUN_00411dfc duplicate buffer    -> Mixer::Duplicate
// Each slot is assigned to the Music or Sfx bus so the new volume sliders work.
#include "assets/Wav.h"

#include <SDL3/SDL.h>

#include <array>
#include <memory>
#include <mutex>
#include <vector>

namespace cosmic::audio {

enum class Bus { Music, Sfx };

class Mixer {
public:
    static constexpr int kSlots = 70;
    static constexpr int kRate = 48000;

    bool Init();
    void Shutdown();

    void Load(int slot, const assets::Pcm& pcm, Bus bus);
    void Duplicate(int fromSlot, int toSlot);
    bool IsLoaded(int slot) const;
    void Play(int slot, bool loop = false);
    void PlayIfIdle(int slot, bool loop = false);
    void Stop(int slot);
    void StopAll();
    bool IsPlaying(int slot) const;
    void SetSlotGain(int slot, float gain);

    void SetVolumes(float master, float music, float sfx);
    void SetPaused(bool paused);

private:
    struct Clip { std::vector<float> stereo; }; // 48 kHz interleaved stereo
    struct Voice {
        std::shared_ptr<const Clip> clip;
        size_t pos = 0;   // in frames
        bool playing = false, loop = false;
        float gain = 1.f;
        Bus bus = Bus::Sfx;
    };

    static void SDLCALL Callback(void* user, SDL_AudioStream* stream, int additional, int total);
    void Mix(float* out, int frames);

    SDL_AudioStream* stream_ = nullptr;
    mutable std::mutex mutex_;
    std::array<Voice, kSlots> voices_{};
    float master_ = 1.f, music_ = 0.8f, sfx_ = 1.f;
    std::vector<float> scratch_;
};

} // namespace cosmic::audio
