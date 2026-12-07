#pragma once

#include "Assets.hpp"
#include "Constants.hpp"
#include <SFML/Graphics.hpp>
#include <optional>
#include <vector>

namespace zuma
{
    struct Projectile
    {
        sf::Vector2f pos;
        sf::Vector2f vel;
        MarbleColor color = MarbleColor::Red;
        float rollDist = 0.f;
    };

    class Frog
    {
    public:
        void reset(sf::Vector2f position, int numColors);

        void aimAt(sf::Vector2f targetWorldPos);
        void update(float dt);

        void beginDraw();
        void cancelDraw();
        std::optional<Projectile> releaseShot(const std::vector<MarbleColor>& activeColors);

        void swapColors();
        void syncWithActiveColors(const std::vector<MarbleColor>& activeColors);

        bool isDrawing() const { return m_isDrawing; }
        sf::Vector2f position() const { return m_pos; }
        MarbleColor currentColor() const { return m_currentColor; }
        MarbleColor nextColor() const { return m_nextColor; }

        void draw(sf::RenderTarget& target, const Assets& assets) const;

    private:
        MarbleColor pickRandomColor(const std::vector<MarbleColor>& activeColors) const;
        int currentFrameIndex() const;

        sf::Vector2f m_pos{ 453.f, 417.f };
        sf::Vector2f m_aimDir{ 0.f, -1.f };
        float m_aimAngleDeg = -90.f;
        int m_numColors = 4;

        MarbleColor m_currentColor = MarbleColor::Red;
        MarbleColor m_nextColor = MarbleColor::Blue;
        float m_cooldown = 0.f;
        float m_recoil = 0.f;

        bool m_isDrawing = false;
        float m_drawElapsed = 0.f;
        float m_releaseTimer = 0.f;
    };
}
