#include "Frog.hpp"
#include <algorithm>
#include <cmath>
#include <random>

namespace zuma
{
    namespace
    {
        constexpr float kFullDrawTime = 0.12f;
        constexpr float kReleaseAnimTime = 0.14f;
        constexpr float kShooterScale = 2.65f;

        std::mt19937& frogRng()
        {
            static std::mt19937 gen(std::random_device{}());
            return gen;
        }
    }

    void Frog::reset(sf::Vector2f position, int numColors)
    {
        m_pos = position;
        m_numColors = std::clamp(numColors, 3, static_cast<int>(MarbleColor::Count));
        m_aimDir = { 0.f, -1.f };
        m_aimAngleDeg = -90.f;
        m_cooldown = 0.f;
        m_recoil = 0.f;
        m_isDrawing = false;
        m_drawElapsed = 0.f;
        m_releaseTimer = 0.f;

        std::vector<MarbleColor> empty;
        m_currentColor = pickRandomColor(empty);
        m_nextColor = pickRandomColor(empty);
    }

    MarbleColor Frog::pickRandomColor(const std::vector<MarbleColor>& activeColors) const
    {
        if (!activeColors.empty())
        {
            std::uniform_int_distribution<std::size_t> dist(0, activeColors.size() - 1);
            return activeColors[dist(frogRng())];
        }
        std::uniform_int_distribution<int> dist(0, m_numColors - 1);
        return static_cast<MarbleColor>(dist(frogRng()));
    }

    void Frog::aimAt(sf::Vector2f targetWorldPos)
    {
        const sf::Vector2f delta = targetWorldPos - m_pos;
        if (vecLengthSq(delta) < 4.f)
            return;

        m_aimDir = normalizeSafe(delta, m_aimDir);
        m_aimAngleDeg = std::atan2(m_aimDir.y, m_aimDir.x) * (180.f / 3.14159265f);
    }

    void Frog::update(float dt)
    {
        m_cooldown = std::max(0.f, m_cooldown - dt);
        m_recoil = std::max(0.f, m_recoil - dt * 50.f);
        m_releaseTimer = std::max(0.f, m_releaseTimer - dt);

        if (m_isDrawing)
            m_drawElapsed = std::min(kFullDrawTime, m_drawElapsed + dt);
    }

    void Frog::beginDraw()
    {
        if (m_cooldown > 0.f)
            return;

        m_isDrawing = true;
        m_drawElapsed = 0.f;
    }

    void Frog::cancelDraw()
    {
        m_isDrawing = false;
        m_drawElapsed = 0.f;
    }

    std::optional<Projectile> Frog::releaseShot(const std::vector<MarbleColor>& activeColors)
    {
        if (!m_isDrawing)
            return std::nullopt;

        const float charge = std::clamp(m_drawElapsed / kFullDrawTime, 0.f, 1.f);
        m_isDrawing = false;
        m_drawElapsed = 0.f;
        m_releaseTimer = kReleaseAnimTime;
        m_cooldown = FIRE_COOLDOWN;
        m_recoil = 6.f + 4.f * charge;

        Projectile proj;
        proj.pos = m_pos + m_aimDir * 78.f;
        proj.vel = m_aimDir * (PROJECTILE_SPEED * (0.95f + 0.25f * charge));
        proj.color = m_currentColor;

        m_currentColor = m_nextColor;
        m_nextColor = pickRandomColor(activeColors);
        return proj;
    }

    void Frog::swapColors()
    {
        std::swap(m_currentColor, m_nextColor);
    }

    void Frog::syncWithActiveColors(const std::vector<MarbleColor>& activeColors)
    {
        if (activeColors.empty())
            return;

        auto contains = [&activeColors](MarbleColor c)
        {
            return std::find(activeColors.begin(), activeColors.end(), c) != activeColors.end();
        };

        if (!contains(m_currentColor))
            m_currentColor = pickRandomColor(activeColors);
        if (!contains(m_nextColor))
            m_nextColor = pickRandomColor(activeColors);
    }

    int Frog::currentFrameIndex() const
    {
        if (m_isDrawing)
        {
            const float ratio = m_drawElapsed / kFullDrawTime;
            if (ratio >= 0.85f) return 3; // full_draw
            if (ratio >= 0.45f) return 2; // pull_2
            return 1;                     // pull_1
        }
        if (m_releaseTimer > 0.f)
        {
            return (m_releaseTimer > kReleaseAnimTime * 0.55f) ? 4 : 5; // release -> follow_through
        }
        return 0; // idle
    }

    void Frog::draw(sf::RenderTarget& target, const Assets& assets) const
    {
        const float charge = m_isDrawing ? std::clamp(m_drawElapsed / kFullDrawTime, 0.f, 1.f) : 0.f;

        // Dotted aim sight (extends slightly and glows gold when slingshot is drawn)
        const sf::Color aimTint = (charge > 0.8f) ? HUD_GOLD_ACCENT : getParticleColor(m_currentColor);
        const int dotCount = m_isDrawing ? 8 : 6;
        for (int i = 1; i <= dotCount; ++i)
        {
            const float dist = 94.f + static_cast<float>(i) * 26.f;
            const auto alpha = static_cast<std::uint8_t>(std::max(30, 180 - i * 20));
            const float radius = (charge > 0.8f) ? 3.5f : 2.8f;
            sf::CircleShape dot(radius);
            dot.setOrigin({ radius, radius });
            dot.setPosition(m_pos + m_aimDir * dist);
            dot.setFillColor(sf::Color(aimTint.r, aimTint.g, aimTint.b, alpha));
            target.draw(dot);
        }

        const sf::Vector2f drawPos = m_pos - m_aimDir * m_recoil;

        // Ground shadow under character
        sf::CircleShape shadow(44.f);
        shadow.setOrigin({ 44.f, 44.f });
        shadow.setPosition({ drawPos.x + 4.f, drawPos.y + 6.f });
        shadow.setFillColor(sf::Color(16, 12, 8, 115));
        target.draw(shadow);

        // Animated 6-frame shooter spritesheet (each frame is 32x48; gold backpack ring at (16, 38.5))
        const int frame = currentFrameIndex();
        sf::Sprite shooter(assets.shooterSheetTexture, sf::IntRect({ frame * 32, 0 }, { 32, 48 }));
        shooter.setOrigin({ 16.f, 38.5f });
        shooter.setPosition(drawPos);
        shooter.setScale({ kShooterScale, kShooterScale });
        shooter.setRotation(sf::degrees(m_aimAngleDeg + 90.f));
        target.draw(shooter);

        // Loaded fruit in the slingshot pouch/forks (pulls back cleanly during frames 1..3)
        if (m_releaseTimer <= 0.04f)
        {
            const float forkDist = 74.f - 30.f * charge;
            drawMarbleSprite(target, assets, drawPos + m_aimDir * forkDist, m_currentColor, 0.82f, 0.f, false);
        }

        // Next fruit orb nested inside the gold backpack ring
        drawMarbleSprite(target, assets, drawPos, m_nextColor, 0.56f, 0.f, false);
    }
}
