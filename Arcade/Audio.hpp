#pragma once

#include <SFML/Audio.hpp>
#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace zuma
{
    enum class Sfx : std::size_t
    {
        Shoot = 0,
        Insert,
        Swap,
        Pop,
        UiClick,
        StageClear,
        LifeLost,
        Victory,
        Count
    };

    /// Synthesizes retro-temple sound effects and a seamlessly looping marimba/drum soundtrack.
    class AudioSystem
    {
    public:
        void init();

        void startMusic();
        void setMusicDucked(bool ducked);

        void playSfx(Sfx effect, float pitch = 1.f);

        void toggleMuted();
        bool isMuted() const { return m_muted; }

    private:
        void buildSfxBuffers();
        void buildBgmBuffer();

        std::array<sf::SoundBuffer, static_cast<std::size_t>(Sfx::Count)> m_sfxBuffers;
        sf::SoundBuffer m_bgmBuffer;

        std::vector<sf::Sound> m_voices;
        std::optional<sf::Sound> m_bgmSound;

        bool m_initialized = false;
        bool m_muted = false;
        bool m_ducked = false;
    };
}
