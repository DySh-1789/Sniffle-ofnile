#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

#include "core/types.hpp"

namespace nb {

constexpr int AUDIO_SAMPLE_RATE = 44100;
constexpr int AUDIO_MAX_VOICES = 16;

struct SoundClip {
    std::vector<int16_t> samples;  // mono 16-bit PCM @ 44100 Hz
};

struct ActiveVoice {
    int sfxId = -1;
    size_t pos = 0;
    float gain = 1.0f;
    bool active = false;
};

class AudioMixer {
public:
    AudioMixer();

    void init();
    void play(SfxId id, float gain = 1.0f);
    void setAmbientEnabled(bool enabled);
    void setMasterVolume(float vol);

    // Fill stereo interleaved 16-bit PCM (outSamples must have frameCount * 2 elements).
    void mixStereo(int16_t* outSamples, size_t frameCount);

    const SoundClip& clip(SfxId id) const { return clips_[static_cast<size_t>(id)]; }

private:
    std::array<SoundClip, SFX_COUNT> clips_;
    std::array<ActiveVoice, AUDIO_MAX_VOICES> voices_;
    std::atomic_flag lock_ = ATOMIC_FLAG_INIT;
    std::atomic<bool> ambientEnabled_{false};
    std::atomic<float> masterVolume_{0.75f};
    uint64_t ambientSamplePos_ = 0;

    void acquireLock();
    void releaseLock();
};

}  // namespace nb
