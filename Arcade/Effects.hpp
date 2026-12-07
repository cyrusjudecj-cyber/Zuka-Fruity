#pragma once

#include "Assets.hpp"
#include "Constants.hpp"
#include <SFML/Graphics.hpp>
#include <string>
#include <vector>

namespace zuma
{
    class Effects
    {
    public:
        void clear();
        void update(float dt);

        void spawnPopBurst(sf::Vector2f pos, MarbleColor color);
        void spawnScorePopup(sf::Vector2f pos, int points, int combo);
        void spawnBanner(const std::string& text, sf::Color color);
        void addScreenShake(float amount);

        sf::Vector2f shakeOffset() const { return m_shakeOffset; }
        void draw(sf::RenderTarget& target, const Assets& assets) const;

    private:
        struct Particle
        {
            sf::Vector2f pos;
            sf::Vector2f vel;
            sf::Color color;
            float size = 6.f;
            float age = 0.f;
            float lifetime = 0.45f;
        };

        struct Ring
        {
            sf::Vector2f pos;
            sf::Color color;
            float age = 0.f;
            float lifetime = 0.32f;
            float maxRadius = 46.f;
        };

        struct Popup
        {
            sf::Vector2f pos;
            std::string label;
            sf::Color color;
            float age = 0.f;
            float lifetime = 0.95f;
            bool large = false;
        };

        struct Banner
        {
            std::string text;
            sf::Color color;
            float age = 0.f;
            float lifetime = 1.05f;
        };

        std::vector<Particle> m_particles;
        std::vector<Ring> m_rings;
        std::vector<Popup> m_popups;
        std::vector<Banner> m_banners;
        float m_shakeStrength = 0.f;
        sf::Vector2f m_shakeOffset{};
    };
}
