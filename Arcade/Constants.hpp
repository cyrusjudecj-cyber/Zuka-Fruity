#pragma once

#include <SFML/Graphics.hpp>
#include <array>
#include <cmath>
#include <cstdint>

namespace zuma
{
    inline constexpr unsigned int WINDOW_WIDTH     = 1280;
    inline constexpr unsigned int WINDOW_HEIGHT    = 720;
    inline constexpr float        PLAYFIELD_WIDTH  = 960.f;
    inline constexpr float        PLAYFIELD_HEIGHT = 720.f;
    inline constexpr float        HUD_PANEL_X      = 960.f;
    inline constexpr float        HUD_PANEL_WIDTH  = 320.f;

    // 12x12 pixel-art fruit sprites scaled 3x = 36x36 px (fits cleanly inside the 42-54 px dirt trail)
    inline constexpr float MARBLE_SPRITE_SCALE = 3.0f;
    inline constexpr float MARBLE_RADIUS       = 18.f;
    inline constexpr float MARBLE_DIAMETER     = MARBLE_RADIUS * 2.f;

    inline constexpr float PROJECTILE_SPEED = 960.f;
    inline constexpr float ROLLBACK_SPEED   = 460.f;
    inline constexpr float RUSH_MULTIPLIER  = 4.5f;
    inline constexpr float DANGER_RATIO     = 0.82f;
    inline constexpr float INSERT_ANIM_TIME = 0.075f;
    inline constexpr float FIRE_COOLDOWN    = 0.14f;
    inline constexpr int   MAX_LIVES        = 3;

    // Meadow & dirt trail palette matching Assets/zuma_grass_theme_960x720.png
    inline const sf::Color GRASS_BG_COLOR       { 84,  144, 54  };
    inline const sf::Color TRACK_OUTER_SHADOW   { 58,  38,  22  };
    inline const sf::Color TRACK_HIGHLIGHT_EDGE { 204, 160, 98  };
    inline const sf::Color TRACK_OUTER_BEVEL    { 110, 78,  46  };
    inline const sf::Color TRACK_RIM_HIGHLIGHT  { 150, 112, 70  };
    inline const sf::Color TRACK_GROOVE_FLOOR   { 132, 96,  58  };

    inline const sf::Color PEDESTAL_SHADOW      { 60,  58,  50  };
    inline const sf::Color PEDESTAL_LIGHT       { 196, 192, 172 };
    inline const sf::Color PEDESTAL_MID         { 110, 106, 92  };
    inline const sf::Color PEDESTAL_INNER       { 160, 156, 138 };

    inline const sf::Color HUD_BG_DARK          { 44,  34,  22  };
    inline const sf::Color HUD_PANEL_FILL       { 66,  50,  34  };
    inline const sf::Color HUD_GOLD_ACCENT      { 238, 192, 68  };
    inline const sf::Color HUD_TEXT_CREAM       { 246, 236, 210 };

    enum class MarbleColor : std::uint8_t
    {
        Red = 0,    // Apple
        Blue,       // Blueberry
        Green,      // Watermelon
        Yellow,     // Lemon
        Purple,     // Plum
        Orange,     // Orange
        Count
    };

    inline const sf::Color& getParticleColor(MarbleColor color)
    {
        static constexpr std::array<sf::Color, static_cast<std::size_t>(MarbleColor::Count)> kColors = {{
            sf::Color(225, 62, 66),   // Apple (Red)
            sf::Color(72, 118, 224),  // Blueberry (Blue)
            sf::Color(62, 194, 88),   // Watermelon (Green)
            sf::Color(246, 214, 58),  // Lemon (Yellow)
            sf::Color(178, 86, 232),  // Plum (Purple)
            sf::Color(246, 144, 42)   // Orange
        }};

        const auto idx = static_cast<std::size_t>(color);
        return kColors[idx < kColors.size() ? idx : 0];
    }

    inline float vecLengthSq(sf::Vector2f v)
    {
        return v.x * v.x + v.y * v.y;
    }

    inline float vecLength(sf::Vector2f v)
    {
        return std::sqrt(vecLengthSq(v));
    }

    inline sf::Vector2f normalizeSafe(sf::Vector2f v, sf::Vector2f fallback = { 1.f, 0.f })
    {
        const float len = vecLength(v);
        if (len < 1e-5f)
            return fallback;
        return { v.x / len, v.y / len };
    }
}
