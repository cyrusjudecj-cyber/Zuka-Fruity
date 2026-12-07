#include "Effects.hpp"
#include <algorithm>
#include <cmath>
#include <random>

namespace zuma
{
    namespace
    {
        std::mt19937& fxRng()
        {
            static std::mt19937 gen(std::random_device{}());
            return gen;
        }
    }

    void Effects::clear()
    {
        m_particles.clear();
        m_rings.clear();
        m_popups.clear();
        m_banners.clear();
        m_shakeStrength = 0.f;
        m_shakeOffset = {};
    }

    void Effects::spawnPopBurst(sf::Vector2f pos, MarbleColor color)
    {
        const sf::Color baseCol = getParticleColor(color);
        std::uniform_real_distribution<float> angleDist(0.f, 6.283185f);
        std::uniform_real_distribution<float> speedDist(90.f, 270.f);
        std::uniform_real_distribution<float> sizeDist(4.f, 8.f);

        for (int i = 0; i < 12; ++i)
        {
            const float a = angleDist(fxRng());
            const float spd = speedDist(fxRng());
            const sf::Color pCol = (i % 4 == 0)
                ? sf::Color(255, 245, 210)
                : baseCol;
            m_particles.push_back({
                pos,
                { std::cos(a) * spd, std::sin(a) * spd },
                pCol,
                sizeDist(fxRng()),
                0.f,
                0.44f
            });
        }

        m_rings.push_back({ pos, baseCol, 0.f, 0.30f, 44.f });
    }

    void Effects::spawnScorePopup(sf::Vector2f pos, int points, int combo)
    {
        std::string text = "+" + std::to_string(points);
        sf::Color col = HUD_TEXT_CREAM;
        bool big = false;

        if (combo >= 2)
        {
            text += "  x" + std::to_string(combo) + "!";
            col = HUD_GOLD_ACCENT;
            big = true;
        }

        m_popups.push_back({ pos, text, col, 0.f, 0.95f, big });
    }

    void Effects::spawnBanner(const std::string& text, sf::Color color)
    {
        m_banners.push_back({ text, color, 0.f, 1.05f });
        if (m_banners.size() > 3)
            m_banners.erase(m_banners.begin());
    }

    void Effects::addScreenShake(float amount)
    {
        m_shakeStrength = std::min(14.f, m_shakeStrength + amount);
    }

    void Effects::update(float dt)
    {
        for (auto& p : m_particles)
        {
            p.age += dt;
            p.pos += p.vel * dt;
            p.vel *= std::max(0.f, 1.f - 4.5f * dt);
        }
        m_particles.erase(
            std::remove_if(m_particles.begin(), m_particles.end(),
                           [](const Particle& p) { return p.age >= p.lifetime; }),
            m_particles.end());

        for (auto& r : m_rings)
            r.age += dt;
        m_rings.erase(
            std::remove_if(m_rings.begin(), m_rings.end(),
                           [](const Ring& r) { return r.age >= r.lifetime; }),
            m_rings.end());

        for (auto& pop : m_popups)
        {
            pop.age += dt;
            pop.pos.y -= 44.f * dt;
        }
        m_popups.erase(
            std::remove_if(m_popups.begin(), m_popups.end(),
                           [](const Popup& pop) { return pop.age >= pop.lifetime; }),
            m_popups.end());

        for (auto& b : m_banners)
            b.age += dt;
        m_banners.erase(
            std::remove_if(m_banners.begin(), m_banners.end(),
                           [](const Banner& b) { return b.age >= b.lifetime; }),
            m_banners.end());

        if (m_shakeStrength > 0.2f)
        {
            std::uniform_real_distribution<float> jitter(-m_shakeStrength, m_shakeStrength);
            m_shakeOffset = { jitter(fxRng()), jitter(fxRng()) };
            m_shakeStrength *= std::max(0.f, 1.f - 10.f * dt);
        }
        else
        {
            m_shakeStrength = 0.f;
            m_shakeOffset = {};
        }
    }

    void Effects::draw(sf::RenderTarget& target, const Assets& assets) const
    {
        for (const auto& r : m_rings)
        {
            const float t = r.age / r.lifetime;
            const float rad = 14.f + (r.maxRadius - 14.f) * t;
            const auto alpha = static_cast<std::uint8_t>((1.f - t) * 210.f);

            sf::CircleShape ring(rad);
            ring.setOrigin({ rad, rad });
            ring.setPosition(r.pos);
            ring.setFillColor(sf::Color::Transparent);
            ring.setOutlineThickness(3.f * (1.f - t * 0.5f));
            ring.setOutlineColor(sf::Color(r.color.r, r.color.g, r.color.b, alpha));
            target.draw(ring);
        }

        if (!m_particles.empty())
        {
            // Batch every particle square into a single vertex array / draw call
            sf::VertexArray quads(sf::PrimitiveType::Triangles, m_particles.size() * 6);
            std::size_t v = 0;
            for (const auto& p : m_particles)
            {
                const float t = p.age / p.lifetime;
                const auto alpha = static_cast<std::uint8_t>((1.f - t) * 255.f);
                const sf::Color col(p.color.r, p.color.g, p.color.b, alpha);
                const float h = p.size * 0.5f;
                const sf::Vector2f tl{ p.pos.x - h, p.pos.y - h };
                const sf::Vector2f tr{ p.pos.x + h, p.pos.y - h };
                const sf::Vector2f br{ p.pos.x + h, p.pos.y + h };
                const sf::Vector2f bl{ p.pos.x - h, p.pos.y + h };
                quads[v++] = sf::Vertex{ tl, col };
                quads[v++] = sf::Vertex{ tr, col };
                quads[v++] = sf::Vertex{ br, col };
                quads[v++] = sf::Vertex{ tl, col };
                quads[v++] = sf::Vertex{ br, col };
                quads[v++] = sf::Vertex{ bl, col };
            }
            target.draw(quads);
        }

        if (!assets.fontLoaded)
            return;

        for (const auto& pop : m_popups)
        {
            const float t = pop.age / pop.lifetime;
            const auto alpha = static_cast<std::uint8_t>((1.f - t) * 255.f);

            sf::Text txt(assets.font, pop.label, pop.large ? 24u : 20u);
            txt.setStyle(sf::Text::Bold);
            const auto bounds = txt.getLocalBounds();
            txt.setOrigin({ bounds.position.x + bounds.size.x * 0.5f,
                            bounds.position.y + bounds.size.y * 0.5f });
            txt.setPosition(pop.pos);
            txt.setFillColor(sf::Color(pop.color.r, pop.color.g, pop.color.b, alpha));
            txt.setOutlineThickness(2.f);
            txt.setOutlineColor(sf::Color(20, 14, 10, alpha));
            target.draw(txt);
        }

        // Big candy-crush style streak banner across the top of the playfield
        for (const auto& banner : m_banners)
        {
            const float t = std::clamp(banner.age / banner.lifetime, 0.f, 1.f);
            const float fade = (t < 0.65f) ? 1.f : 1.f - (t - 0.65f) / 0.35f;
            const auto alpha = static_cast<std::uint8_t>(std::clamp(fade, 0.f, 1.f) * 255.f);
            const float pop = 1.f + 0.30f * std::exp(-t * 15.f);

            sf::Text txt(assets.font, banner.text, 42u);
            txt.setStyle(sf::Text::Bold);
            const auto bounds = txt.getLocalBounds();
            txt.setOrigin({ bounds.position.x + bounds.size.x * 0.5f,
                            bounds.position.y + bounds.size.y * 0.5f });
            txt.setPosition({ PLAYFIELD_WIDTH * 0.5f, 238.f - 22.f * t });
            txt.setScale({ pop, pop });
            txt.setFillColor(sf::Color(banner.color.r, banner.color.g, banner.color.b, alpha));
            txt.setOutlineThickness(4.f);
            txt.setOutlineColor(sf::Color(24, 16, 10, alpha));
            target.draw(txt);
        }
    }
}
