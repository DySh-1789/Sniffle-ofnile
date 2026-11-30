#include "audio/audio_synth.hpp"

#include <algorithm>
#include <cmath>

namespace nb {

namespace {

uint32_t nextNoise(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return state;
}

float randFloat(uint32_t& state) {
    return (static_cast<float>(nextNoise(state) >> 8) / 16777215.0f) * 2.0f - 1.0f;
}

int16_t clampSample(float v) {
    v = std::clamp(v, -1.0f, 1.0f);
    return static_cast<int16_t>(v * 32000.0f);
}

SoundClip makePistol() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.14f);
    c.samples.resize(n);
    uint32_t rng = 12345u;
    float phase = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float env = std::exp(-t * 28.0f);
        float freq = 980.0f * std::exp(-t * 16.0f) + 120.0f;
        phase += TWO_PI * freq / AUDIO_SAMPLE_RATE;
        float tone = std::sin(phase) * 0.65f + (std::sin(phase * 2.0f) > 0.0f ? 0.25f : -0.25f);
        float punch = randFloat(rng) * std::exp(-t * 60.0f) * 0.45f;
        c.samples[i] = clampSample((tone * env + punch) * 0.85f);
    }
    return c;
}

SoundClip makeShotgun() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.42f);
    c.samples.resize(n);
    uint32_t rng = 54321u;
    float lp = 0.0f;
    float phase = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float noise = randFloat(rng);
        lp = lp * 0.72f + noise * 0.28f;
        float blastEnv = std::exp(-t * 10.5f);
        float freq = 150.0f * std::exp(-t * 9.0f) + 42.0f;
        phase += TWO_PI * freq / AUDIO_SAMPLE_RATE;
        float boom = std::sin(phase) * std::exp(-t * 14.0f) * 0.75f;
        // Mechanical pump click around 0.24s - 0.34s
        float click = 0.0f;
        if (t > 0.22f && t < 0.27f) {
            click = std::sin((t - 0.22f) * TWO_PI * 620.0f) * std::exp(-(t - 0.22f) * 55.0f) * 0.35f;
        } else if (t > 0.29f && t < 0.35f) {
            click = std::sin((t - 0.29f) * TWO_PI * 780.0f) * std::exp(-(t - 0.29f) * 55.0f) * 0.35f;
        }
        c.samples[i] = clampSample((lp * blastEnv * 1.25f + boom + click) * 0.92f);
    }
    return c;
}

SoundClip makePlasma() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.16f);
    c.samples.resize(n);
    float phase = 0.0f;
    float phase2 = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float env = std::exp(-t * 20.0f);
        float freq = 1400.0f * std::exp(-t * 11.0f) + 220.0f;
        phase += TWO_PI * freq / AUDIO_SAMPLE_RATE;
        phase2 += TWO_PI * (freq * 1.505f) / AUDIO_SAMPLE_RATE;
        float s = std::sin(phase) * 0.55f + std::sin(phase2) * 0.35f;
        // Slight wavefolding buzz
        s = std::tanh(s * 2.2f);
        c.samples[i] = clampSample(s * env * 0.75f);
    }
    return c;
}

SoundClip makeRobotHit() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.12f);
    c.samples.resize(n);
    uint32_t rng = 7777u;
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float env = std::exp(-t * 32.0f);
        float clang = std::sin(TWO_PI * 460.0f * t) * 0.4f + std::sin(TWO_PI * 733.0f * t) * 0.35f +
                      std::sin(TWO_PI * 1120.0f * t) * 0.25f;
        float spark = randFloat(rng) * 0.3f;
        c.samples[i] = clampSample((clang + spark) * env * 0.75f);
    }
    return c;
}

SoundClip makeRobotAlert() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.22f);
    c.samples.resize(n);
    float phase = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float freq = (t < 0.10f) ? 340.0f : 520.0f;
        phase += TWO_PI * freq / AUDIO_SAMPLE_RATE;
        float env = std::min(1.0f, t * 40.0f) * std::exp(-t * 8.0f);
        float sq = std::sin(phase) > 0.0f ? 0.55f : -0.55f;
        c.samples[i] = clampSample(sq * env * 0.65f);
    }
    return c;
}

SoundClip makeRobotShoot() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.15f);
    c.samples.resize(n);
    float phase = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float freq = 820.0f * std::exp(-t * 14.0f) + 180.0f;
        phase += TWO_PI * freq / AUDIO_SAMPLE_RATE;
        float env = std::exp(-t * 22.0f);
        c.samples[i] = clampSample(std::tanh(std::sin(phase) * 2.4f) * env * 0.65f);
    }
    return c;
}

SoundClip makeExplosion() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.62f);
    c.samples.resize(n);
    uint32_t rng = 99991u;
    float lp = 0.0f;
    float phase = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float noise = randFloat(rng);
        lp = lp * 0.86f + noise * 0.14f;
        float env = std::exp(-t * 5.2f);
        float freq = 95.0f * std::exp(-t * 4.5f) + 28.0f;
        phase += TWO_PI * freq / AUDIO_SAMPLE_RATE;
        float sub = std::sin(phase) * std::exp(-t * 6.5f) * 0.8f;
        c.samples[i] = clampSample(std::tanh((lp * 2.3f * env + sub) * 1.15f) * 0.95f);
    }
    return c;
}

SoundClip makeDoor() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.36f);
    c.samples.resize(n);
    uint32_t rng = 31337u;
    float bp = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float env = std::sin(PI * std::min(1.0f, t / 0.36f));
        float noise = randFloat(rng);
        bp = bp * 0.82f + noise * 0.18f;
        float hum = std::sin(TWO_PI * (90.0f + 50.0f * t) * t) * 0.35f;
        c.samples[i] = clampSample((bp * 0.7f + hum) * env * 0.65f);
    }
    return c;
}

SoundClip makeLocked() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.22f);
    c.samples.resize(n);
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float gate = (t < 0.08f || (t > 0.11f && t < 0.20f)) ? 1.0f : 0.0f;
        float s = (std::sin(TWO_PI * 160.0f * t) > 0.0f ? 0.5f : -0.5f) * gate;
        c.samples[i] = clampSample(s * 0.6f);
    }
    return c;
}

SoundClip makePickup() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.20f);
    c.samples.resize(n);
    const float notes[3] = {523.25f, 659.25f, 783.99f};
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        int idx = std::min(2, static_cast<int>(t / 0.065f));
        float localT = t - idx * 0.065f;
        float env = std::exp(-localT * 18.0f);
        float s = std::sin(TWO_PI * notes[idx] * t) * 0.7f + std::sin(TWO_PI * notes[idx] * 2.0f * t) * 0.2f;
        c.samples[i] = clampSample(s * env * 0.65f);
    }
    return c;
}

SoundClip makeKeycard() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.34f);
    c.samples.resize(n);
    const float notes[4] = {440.0f, 554.37f, 659.25f, 880.0f};
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        int idx = std::min(3, static_cast<int>(t / 0.08f));
        float localT = t - idx * 0.08f;
        float env = std::exp(-localT * 12.0f);
        float s = std::sin(TWO_PI * notes[idx] * t) * 0.75f + std::sin(TWO_PI * notes[idx] * 1.5f * t) * 0.2f;
        c.samples[i] = clampSample(s * env * 0.75f);
    }
    return c;
}

SoundClip makePlayerHurt() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.18f);
    c.samples.resize(n);
    uint32_t rng = 42424u;
    float phase = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float freq = 190.0f * std::exp(-t * 10.0f) + 55.0f;
        phase += TWO_PI * freq / AUDIO_SAMPLE_RATE;
        float env = std::exp(-t * 18.0f);
        float s = std::sin(phase) * 0.75f + randFloat(rng) * 0.25f;
        c.samples[i] = clampSample(s * env * 0.85f);
    }
    return c;
}

SoundClip makeMenuBeep(float freq, float dur) {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * dur);
    c.samples.resize(n);
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        float env = std::exp(-t * 24.0f);
        float s = std::sin(TWO_PI * freq * t);
        c.samples[i] = clampSample(s * env * 0.55f);
    }
    return c;
}

SoundClip makeLevelClear() {
    SoundClip c;
    int n = static_cast<int>(AUDIO_SAMPLE_RATE * 0.55f);
    c.samples.resize(n);
    const float notes[4] = {392.0f, 493.88f, 587.33f, 783.99f};
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / AUDIO_SAMPLE_RATE;
        int idx = std::min(3, static_cast<int>(t / 0.11f));
        float env = std::exp(-std::max(0.0f, t - idx * 0.11f) * 6.5f);
        float s = std::sin(TWO_PI * notes[idx] * t) * 0.65f +
                  std::sin(TWO_PI * notes[idx] * 0.5f * t) * 0.25f;
        c.samples[i] = clampSample(s * env * 0.75f);
    }
    return c;
}

}  // namespace

AudioMixer::AudioMixer() = default;

void AudioMixer::acquireLock() {
    while (lock_.test_and_set(std::memory_order_acquire)) {
    }
}

void AudioMixer::releaseLock() {
    lock_.clear(std::memory_order_release);
}

void AudioMixer::init() {
    clips_[SFX_PISTOL] = makePistol();
    clips_[SFX_SHOTGUN] = makeShotgun();
    clips_[SFX_PLASMA] = makePlasma();
    clips_[SFX_ROBOT_HIT] = makeRobotHit();
    clips_[SFX_ROBOT_ALERT] = makeRobotAlert();
    clips_[SFX_ROBOT_SHOOT] = makeRobotShoot();
    clips_[SFX_EXPLOSION] = makeExplosion();
    clips_[SFX_DOOR] = makeDoor();
    clips_[SFX_LOCKED] = makeLocked();
    clips_[SFX_PICKUP] = makePickup();
    clips_[SFX_KEYCARD] = makeKeycard();
    clips_[SFX_PLAYER_HURT] = makePlayerHurt();
    clips_[SFX_MENU_MOVE] = makeMenuBeep(620.0f, 0.06f);
    clips_[SFX_MENU_SELECT] = makeMenuBeep(880.0f, 0.12f);
    clips_[SFX_LEVEL_CLEAR] = makeLevelClear();
}

void AudioMixer::play(SfxId id, float gain) {
    if (id < 0 || id >= SFX_COUNT) return;
    gain = std::clamp(gain, 0.0f, 1.5f);
    if (gain <= 0.01f) return;

    acquireLock();
    int slot = -1;
    size_t maxPos = 0;
    int oldestSlot = 0;
    for (int i = 0; i < AUDIO_MAX_VOICES; ++i) {
        if (!voices_[i].active) {
            slot = i;
            break;
        }
        if (voices_[i].pos >= maxPos) {
            maxPos = voices_[i].pos;
            oldestSlot = i;
        }
    }
    if (slot < 0) slot = oldestSlot;
    voices_[slot].sfxId = static_cast<int>(id);
    voices_[slot].pos = 0;
    voices_[slot].gain = gain;
    voices_[slot].active = true;
    releaseLock();
}

void AudioMixer::setAmbientEnabled(bool enabled) {
    ambientEnabled_.store(enabled, std::memory_order_relaxed);
}

void AudioMixer::setMasterVolume(float vol) {
    masterVolume_.store(std::clamp(vol, 0.0f, 1.0f), std::memory_order_relaxed);
}

void AudioMixer::mixStereo(int16_t* outSamples, size_t frameCount) {
    if (!outSamples || frameCount == 0) return;

    const float master = masterVolume_.load(std::memory_order_relaxed);
    const bool ambient = ambientEnabled_.load(std::memory_order_relaxed);

    // Subtle dark cyber-industrial bass pulse (110 BPM eighth-note pattern)
    static constexpr float kBassPattern[8] = {55.0f, 55.0f, 65.41f, 55.0f, 55.0f, 73.42f, 65.41f, 49.0f};

    acquireLock();
    for (size_t f = 0; f < frameCount; ++f) {
        float mix = 0.0f;

        if (ambient) {
            double t = static_cast<double>(ambientSamplePos_) / static_cast<double>(AUDIO_SAMPLE_RATE);
            double beat = t * (110.0 / 60.0) * 2.0;  // 8th notes
            int step = static_cast<int>(beat) & 7;
            float frac = static_cast<float>(beat - std::floor(beat));
            float env = std::exp(-frac * 4.2f);
            float freq = kBassPattern[step];
            float bass = std::sin(TWO_PI * freq * static_cast<float>(t)) * 0.7f +
                         std::sin(TWO_PI * freq * 2.0f * static_cast<float>(t)) * 0.25f;
            float pad = std::sin(TWO_PI * 110.0f * static_cast<float>(t)) * 0.15f;
            mix += (bass * env + pad) * 0.09f;
            ++ambientSamplePos_;
        }

        for (auto& v : voices_) {
            if (!v.active) continue;
            const auto& clipSamples = clips_[static_cast<size_t>(v.sfxId)].samples;
            if (v.pos >= clipSamples.size()) {
                v.active = false;
                continue;
            }
            mix += (static_cast<float>(clipSamples[v.pos]) / 32768.0f) * v.gain;
            ++v.pos;
            if (v.pos >= clipSamples.size()) {
                v.active = false;
            }
        }

        // Soft limiter to prevent harsh digital clipping
        float limited = std::tanh(mix * master);
        int16_t s16 = static_cast<int16_t>(std::clamp(limited, -1.0f, 1.0f) * 32000.0f);
        outSamples[f * 2] = s16;
        outSamples[f * 2 + 1] = s16;
    }
    releaseLock();
}

}  // namespace nb
