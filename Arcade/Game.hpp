#pragma once

#include "Assets.hpp"
#include "Audio.hpp"
#include "Constants.hpp"
#include "Effects.hpp"
#include "Frog.hpp"
#include "LevelData.hpp"
#include "MarbleChain.hpp"
#include "Path.hpp"
#include <SFML/Graphics.hpp>
#include <functional>
#include <string>
#include <vector>

namespace zuma
{
    class Game
    {
    public:
        Game();
        void run();

    private:
        enum class State
        {
            Title,
            StageSelect,
            Playing,
            Paused,
            LifeLost,
            LevelClear,
            GameOver,
            Victory
        };

        struct UiButton
        {
            sf::FloatRect bounds;
            std::string label;
            std::function<void()> onClick;
            bool primary = false;
        };

        void createWindow(bool fullscreen);
        void toggleFullscreen();
        void updateBaseView();

        void startNewRun(std::size_t startLevelIndex);
        float runProgress() const;
        void loadLevel(std::size_t index);
        void handleEvents();
        void update(float dt);
        void updateProjectiles(float dt);
        void render();

        std::vector<UiButton> buildActiveMenuButtons();
        std::vector<UiButton> buildHudButtons();
        bool tryClickButtons(const std::vector<UiButton>& buttons, sf::Vector2f worldPos);
        void drawButtons(const std::vector<UiButton>& buttons, bool showFlankingMarbles);

        void drawMenuBackground();
        void drawMainMenu();
        void drawStageSelectMenu();
        void drawHudPanel();
        void drawOverlayWithButtons(const std::string& heading,
                                    const std::string& subtext,
                                    sf::Color accent,
                                    const std::vector<UiButton>& buttons);
        void drawCenteredText(const std::string& str,
                              sf::Vector2f center,
                              unsigned int size,
                              sf::Color color,
                              bool bold = true);

        // Shared UI chrome: gradient cards, corner ornaments, headings and vignette.
        void drawPanelCard(sf::FloatRect rect, sf::Color border);
        void drawCornerOrnaments(sf::FloatRect rect, sf::Color color, float size);
        void drawSectionTitle(const std::string& label, sf::Vector2f center, sf::Color color);
        void drawTextShadowed(const std::string& str, sf::Vector2f center, unsigned int size,
                              sf::Color color, bool bold = true);
        void drawKeyRow(const std::string& key, const std::string& action, float y);
        void drawVignette();
        float measureTextWidth(const std::string& str, unsigned int size, bool bold) const;
        float measureTextWidthIn(const sf::Font& font, const std::string& str,
                                 unsigned int size, bool bold) const;
        void drawTitleText(const std::string& str, sf::Vector2f center, unsigned int size,
                           sf::Color color);

        sf::RenderWindow m_window;
        sf::View m_baseView;
        bool m_isFullscreen = false;

        Assets m_assets;
        AudioSystem m_audio;
        Path m_path;
        MarbleChain m_chain;
        Frog m_frog;
        Effects m_effects;
        std::vector<Projectile> m_projectiles;

        State m_state = State::Title;
        std::size_t m_levelIndex = 0;
        std::size_t m_runStartLevel = 0;
        int m_score = 0;
        int m_bestCombo = 1;
        int m_shotStreak = 0;
        int m_bestShotStreak = 0;
        bool m_shotLeftField = false;
        int m_lives = MAX_LIVES;
        float m_elapsedSec = 0.f;
        sf::Vector2f m_mouseWorldPos{ PLAYFIELD_WIDTH * 0.5f, PLAYFIELD_HEIGHT * 0.5f };
    };
}
