#include "Audio.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace zuma
{
    namespace
    {
        constexpr unsigned int kSampleRate = 44100;
        constexpr float kTwoPi = 6.28318530718f;

        float midiToFreq(int midiNote)
        {
            return 440.f * std::pow(2.f, static_cast<float>(midiNote - 69) / 12.f);
        }

        std::int16_t clampSample(float v)
        {
            const float clamped = std::clamp(v, -1.f, 1.f);
            return static_cast<std::int16_t>(clamped * 32760.f);
        }

        bool loadMonoBuffer(sf::SoundBuffer& buf, const std::vector<float>& floatSamples)
        {
            std::vector<std::int16_t> pcm(floatSamples.size());
            for (std::size_t i = 0; i < floatSamples.size(); ++i)
                pcm[i] = clampSample(floatSamples[i]);

            return buf.loadFromSamples(pcm.data(),
                                       pcm.size(),
                                       1,
                                       kSampleRate,
                                       { sf::SoundChannel::Mono });
        }

        void addMarimbaNote(std::vector<float>& mix,
                            float startSec,
                            int midiNote,
                            float durationSec,
                            float amp)
        {
            const std::size_t startIdx = static_cast<std::size_t>(startSec * kSampleRate);
            const std::size_t len = static_cast<std::size_t>(durationSec * kSampleRate);
            const float freq = midiToFreq(midiNote);

            for (std::size_t i = 0; i < len && (startIdx + i) < mix.size(); ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                const float attack = std::min(1.f, t / 0.006f);
                const float env = attack * std::exp(-t * 7.5f);
                const float tone = 0.78f * std::sin(kTwoPi * freq * t) +
                                   0.22f * std::sin(kTwoPi * (freq * 2.f) * t) * std::exp(-t * 14.f);
                mix[startIdx + i] += amp * env * tone;
            }
        }

        void addTempleDrum(std::vector<float>& mix, float startSec, float baseFreq, float amp)
        {
            const std::size_t startIdx = static_cast<std::size_t>(startSec * kSampleRate);
            const std::size_t len = static_cast<std::size_t>(0.22f * kSampleRate);
            float phase = 0.f;

            for (std::size_t i = 0; i < len && (startIdx + i) < mix.size(); ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                const float freq = baseFreq * (0.55f + 0.75f * std::exp(-t * 28.f));
                phase += kTwoPi * freq / static_cast<float>(kSampleRate);
                const float env = std::min(1.f, t / 0.004f) * std::exp(-t * 14.f);
                mix[startIdx + i] += amp * env * std::sin(phase);
            }
        }

        void addShaker(std::vector<float>& mix, float startSec, float amp)
        {
            const std::size_t startIdx = static_cast<std::size_t>(startSec * kSampleRate);
            const std::size_t len = static_cast<std::size_t>(0.045f * kSampleRate);
            std::uint32_t seed = static_cast<std::uint32_t>(startIdx + 1337u);

            for (std::size_t i = 0; i < len && (startIdx + i) < mix.size(); ++i)
            {
                seed = seed * 1664525u + 1013904223u;
                const float noise = (static_cast<float>((seed >> 16) & 0xFFFF) / 32768.f) - 1.f;
                const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                const float env = std::exp(-t * 65.f);
                mix[startIdx + i] += amp * env * noise;
            }
        }
    }

    void AudioSystem::init()
    {
        if (m_initialized)
            return;

        buildSfxBuffers();
        buildBgmBuffer();

        m_voices.reserve(12);
        for (int i = 0; i < 12; ++i)
            m_voices.emplace_back(m_sfxBuffers[0]);

        m_bgmSound.emplace(m_bgmBuffer);
        m_bgmSound->setLooping(true);
        m_bgmSound->setVolume(26.f);

        m_initialized = true;
    }

    void AudioSystem::buildSfxBuffers()
    {
        // 1. Shoot: crisp wooden cannon thump + upward air pop
        {
            const std::size_t n = static_cast<std::size_t>(0.11f * kSampleRate);
            std::vector<float> s(n, 0.f);
            float phase = 0.f;
            for (std::size_t i = 0; i < n; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                const float freq = 420.f - 250.f * (t / 0.11f);
                phase += kTwoPi * freq / static_cast<float>(kSampleRate);
                const float env = std::min(1.f, t / 0.004f) * std::exp(-t * 24.f);
                s[i] = 0.6f * env * std::sin(phase);
            }
            loadMonoBuffer(m_sfxBuffers[static_cast<std::size_t>(Sfx::Shoot)], s);
        }

        // 2. Insert: stone marble clack
        {
            const std::size_t n = static_cast<std::size_t>(0.065f * kSampleRate);
            std::vector<float> s(n, 0.f);
            for (std::size_t i = 0; i < n; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                const float env = std::min(1.f, t / 0.002f) * std::exp(-t * 48.f);
                s[i] = 0.45f * env * (0.65f * std::sin(kTwoPi * 760.f * t) +
                                      0.35f * std::sin(kTwoPi * 1240.f * t));
            }
            loadMonoBuffer(m_sfxBuffers[static_cast<std::size_t>(Sfx::Insert)], s);
        }

        // 3. Swap: quick two-tone wood tap
        {
            const std::size_t n = static_cast<std::size_t>(0.08f * kSampleRate);
            std::vector<float> s(n, 0.f);
            addMarimbaNote(s, 0.00f, 72, 0.045f, 0.40f);
            addMarimbaNote(s, 0.03f, 76, 0.050f, 0.45f);
            loadMonoBuffer(m_sfxBuffers[static_cast<std::size_t>(Sfx::Swap)], s);
        }

        // 4. Pop: bright ascending chime burst
        {
            const std::size_t n = static_cast<std::size_t>(0.22f * kSampleRate);
            std::vector<float> s(n, 0.f);
            float phase = 0.f;
            for (std::size_t i = 0; i < n; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                const float freq = 420.f + 480.f * (1.f - std::exp(-t * 14.f));
                phase += kTwoPi * freq / static_cast<float>(kSampleRate);
                const float env = std::min(1.f, t / 0.005f) * std::exp(-t * 13.f);
                s[i] = 0.55f * env * (0.75f * std::sin(phase) + 0.25f * std::sin(phase * 2.f));
            }
            loadMonoBuffer(m_sfxBuffers[static_cast<std::size_t>(Sfx::Pop)], s);
        }

        // 5. UiClick: crisp tactile tap
        {
            const std::size_t n = static_cast<std::size_t>(0.05f * kSampleRate);
            std::vector<float> s(n, 0.f);
            addMarimbaNote(s, 0.f, 79, 0.05f, 0.42f);
            loadMonoBuffer(m_sfxBuffers[static_cast<std::size_t>(Sfx::UiClick)], s);
        }

        // 6. StageClear: uplifting 4-note temple arpeggio
        {
            const std::size_t n = static_cast<std::size_t>(0.85f * kSampleRate);
            std::vector<float> s(n, 0.f);
            addMarimbaNote(s, 0.00f, 62, 0.30f, 0.45f); // D4
            addMarimbaNote(s, 0.11f, 66, 0.30f, 0.45f); // F#4
            addMarimbaNote(s, 0.22f, 69, 0.35f, 0.48f); // A4
            addMarimbaNote(s, 0.33f, 74, 0.50f, 0.55f); // D5
            loadMonoBuffer(m_sfxBuffers[static_cast<std::size_t>(Sfx::StageClear)], s);
        }

        // 7. LifeLost: descending stone rumble
        {
            const std::size_t n = static_cast<std::size_t>(0.50f * kSampleRate);
            std::vector<float> s(n, 0.f);
            float phase = 0.f;
            for (std::size_t i = 0; i < n; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
                const float freq = 210.f - 135.f * (t / 0.50f);
                phase += kTwoPi * freq / static_cast<float>(kSampleRate);
                const float env = std::min(1.f, t / 0.01f) * std::exp(-t * 4.5f);
                s[i] = 0.65f * env * (0.7f * std::sin(phase) + 0.3f * std::sin(phase * 0.5f));
            }
            loadMonoBuffer(m_sfxBuffers[static_cast<std::size_t>(Sfx::LifeLost)], s);
        }

        // 8. Victory: triumphant temple fanfare
        {
            const std::size_t n = static_cast<std::size_t>(1.25f * kSampleRate);
            std::vector<float> s(n, 0.f);
            addMarimbaNote(s, 0.00f, 62, 0.25f, 0.45f); // D4
            addMarimbaNote(s, 0.12f, 66, 0.25f, 0.45f); // F#4
            addMarimbaNote(s, 0.24f, 69, 0.25f, 0.45f); // A4
            addMarimbaNote(s, 0.36f, 71, 0.25f, 0.45f); // B4
            addMarimbaNote(s, 0.48f, 74, 0.70f, 0.55f); // D5
            addMarimbaNote(s, 0.48f, 69, 0.70f, 0.30f); // A4 harmony
            loadMonoBuffer(m_sfxBuffers[static_cast<std::size_t>(Sfx::Victory)], s);
        }
    }

    void AudioSystem::buildBgmBuffer()
    {
        // 4 bars of 4/4 at 120 BPM = 8.0 seconds seamless loop in D Dorian
        constexpr float kBeatSec = 0.5f;
        constexpr float kEighth = 0.25f;
        constexpr float kLoopSec = 8.0f;
        const std::size_t totalSamples = static_cast<std::size_t>(kLoopSec * kSampleRate);
        std::vector<float> mix(totalSamples, 0.f);

        // Bass progression (D3, C3, Bb2, A2) & temple hand-drums across 16 beats
        const std::array<int, 4> bassRoots = { 50, 48, 46, 45 };
        for (int bar = 0; bar < 4; ++bar)
        {
            const float barT = static_cast<float>(bar) * 4.f * kBeatSec;
            const int root = bassRoots[bar];

            addMarimbaNote(mix, barT + 0.0f * kBeatSec, root,      0.65f, 0.28f);
            addMarimbaNote(mix, barT + 1.5f * kBeatSec, root + 7,  0.45f, 0.22f);
            addMarimbaNote(mix, barT + 2.0f * kBeatSec, root,      0.60f, 0.26f);
            addMarimbaNote(mix, barT + 3.0f * kBeatSec, root + 5,  0.40f, 0.20f);

            // Hand drums + subtle shakers
            addTempleDrum(mix, barT + 0.0f * kBeatSec, 110.f, 0.26f);
            addTempleDrum(mix, barT + 1.5f * kBeatSec, 138.f, 0.17f);
            addTempleDrum(mix, barT + 2.0f * kBeatSec, 108.f, 0.24f);
            addTempleDrum(mix, barT + 3.0f * kBeatSec, 146.f, 0.19f);

            for (int e = 0; e < 8; ++e)
            {
                if (e % 2 == 1)
                    addShaker(mix, barT + static_cast<float>(e) * kEighth, 0.045f);
            }
        }

        // Syncopated D Dorian marimba melody (32 eighth-note slots)
        const std::array<int, 32> melody = {
            62, 0,  65, 69,  0,  67, 65, 0,
            60, 0,  64, 67,  0,  65, 64, 0,
            62, 65, 69, 0,   72, 0,  69, 67,
            65, 0,  64, 62,  64, 0,  69, 0
        };

        for (std::size_t i = 0; i < melody.size(); ++i)
        {
            if (melody[i] > 0)
                addMarimbaNote(mix, static_cast<float>(i) * kEighth, melody[i], 0.42f, 0.22f);
        }

        // Smooth 5ms fade at loop edges + soft limiter to guarantee click-free looping
        const std::size_t edgeSamples = static_cast<std::size_t>(0.005f * kSampleRate);
        for (std::size_t i = 0; i < edgeSamples && i < mix.size(); ++i)
        {
            const float f = static_cast<float>(i) / static_cast<float>(edgeSamples);
            mix[i] *= f;
            mix[mix.size() - 1 - i] *= f;
        }
        for (float& sample : mix)
            sample = std::tanh(sample * 0.85f);

        loadMonoBuffer(m_bgmBuffer, mix);
    }

    void AudioSystem::startMusic()
    {
        if (!m_initialized || !m_bgmSound)
            return;

        if (!m_muted && m_bgmSound->getStatus() != sf::Sound::Status::Playing)
            m_bgmSound->play();
    }

    void AudioSystem::setMusicDucked(bool ducked)
    {
        m_ducked = ducked;
        if (!m_initialized || !m_bgmSound)
            return;

        m_bgmSound->setVolume(m_ducked ? 12.f : 26.f);
    }

    void AudioSystem::playSfx(Sfx effect, float pitch)
    {
        if (!m_initialized || m_muted)
            return;

        const auto idx = static_cast<std::size_t>(effect);
        if (idx >= m_sfxBuffers.size())
            return;

        for (auto& voice : m_voices)
        {
            if (voice.getStatus() != sf::Sound::Status::Playing)
            {
                voice.setBuffer(m_sfxBuffers[idx]);
                voice.setPitch(std::clamp(pitch, 0.5f, 2.0f));
                voice.setVolume(72.f);
                voice.play();
                return;
            }
        }

        // Fallback if all 12 voices are busy: reuse first voice
        if (!m_voices.empty())
        {
            m_voices[0].setBuffer(m_sfxBuffers[idx]);
            m_voices[0].setPitch(std::clamp(pitch, 0.5f, 2.0f));
            m_voices[0].setVolume(72.f);
            m_voices[0].play();
        }
    }

    void AudioSystem::toggleMuted()
    {
        m_muted = !m_muted;
        if (!m_initialized || !m_bgmSound)
            return;

        if (m_muted)
        {
            m_bgmSound->pause();
            for (auto& v : m_voices)
                v.stop();
        }
        else
        {
            m_bgmSound->play();
        }
    }
}
