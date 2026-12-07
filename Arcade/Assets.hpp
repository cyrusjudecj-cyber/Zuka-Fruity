#pragma once

#include "Constants.hpp"
#include <SFML/Graphics.hpp>
#include <array>
#include <string>

namespace zuma
{
    /// Loads and owns all pixel-art fruit, rolling animation, shooter, and meadow textures + font.
    struct Assets
    {
        std::array<sf::Texture, static_cast<std::size_t>(MarbleColor::Count)> marbleTextures;
        sf::Texture fruitsRollSheetTexture;  // 96x72 (8 roll frames x 6 fruit rows of 12x12)
        sf::Texture shooterSheetTexture;     // 192x48 (6 frames of 32x48)
        sf::Texture basketProgressTexture;   // 528x48 (11 fruit-fill frames of 48x48, 0%..100%)
        sf::Texture themeBackgroundTexture;  // 960x720 zuma_grass_theme_960x720.png
        sf::Texture grassTileTexture;        // Cropped 60x60 seamless grass tile for stages 2-5
        sf::Font font;
        bool fontLoaded = false;
        sf::Font titleFont;          // Chewy display face for the fruit wordmark
        bool titleFontLoaded = false;

        /// Loads sprites from Assets/ (falling back to embedded PNGs) and initializes font.
        bool loadAll();

        const sf::Texture& getMarbleTexture(MarbleColor color) const;

        /// Display face for the game wordmark (falls back to the UI font).
        const sf::Font& displayFont() const { return titleFontLoaded ? titleFont : font; }
    };

    /// Draws an upright pixel-art fruit sprite (used in HUD, Menu, and Slingshot pouch).
    void drawMarbleSprite(sf::RenderTarget& target,
                          const Assets& assets,
                          sf::Vector2f pos,
                          MarbleColor color,
                          float scale = 1.f,
                          float spinDeg = 0.f,
                          bool withShadow = true);

    /// Draws a physically rolling fruit frame from fruits_roll_sheet.png aligned to movement direction.
    void drawRollingFruitSprite(sf::RenderTarget& target,
                                const Assets& assets,
                                sf::Vector2f pos,
                                MarbleColor color,
                                float distanceTraveledPx,
                                sf::Vector2f moveDir,
                                float scale = 1.f,
                                bool withShadow = true);
}
