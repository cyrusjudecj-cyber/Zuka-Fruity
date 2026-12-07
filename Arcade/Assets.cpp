#include "Assets.hpp"
#include "EmbeddedAssets.hpp"
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>

namespace zuma
{
    namespace
    {
        constexpr float kFruitCircumferencePx = 2.f * 3.14159265f * MARBLE_RADIUS;
        constexpr int   kRollFrameCount       = 8;
        constexpr int   kFruitCellSize        = 12;

        std::filesystem::path resolveAssetFile(const std::string& filename)
        {
            const std::array<std::filesystem::path, 4> candidates = {
                std::filesystem::path("Assets") / filename,
                std::filesystem::path("..") / "Assets" / filename,
                std::filesystem::path("..") / ".." / "Arcade" / "Assets" / filename,
                std::filesystem::path("Arcade") / "Assets" / filename
            };

            for (const auto& candidate : candidates)
            {
                if (std::filesystem::exists(candidate))
                    return candidate;
            }
            return candidates[0];
        }

        bool loadCrispTexture(sf::Texture& tex,
                              const std::string& filename,
                              const void* fallbackData,
                              std::size_t fallbackSize)
        {
            const auto path = resolveAssetFile(filename);
            const bool loaded = std::filesystem::exists(path)
                ? tex.loadFromFile(path)
                : tex.loadFromMemory(fallbackData, fallbackSize);

            if (!loaded)
            {
                std::cerr << "Failed to load texture: " << path << "\n";
                return false;
            }
            tex.setSmooth(false);
            return true;
        }

        void drawMarbleShadow(sf::RenderTarget& target, sf::Vector2f pos, float scale)
        {
            sf::CircleShape shadow(MARBLE_RADIUS * scale * 0.94f);
            shadow.setOrigin({ shadow.getRadius(), shadow.getRadius() });
            shadow.setPosition({ pos.x + 3.f * scale, pos.y + 4.f * scale });
            shadow.setFillColor(sf::Color(18, 12, 8, 110));
            target.draw(shadow);
        }
    }

    bool Assets::loadAll()
    {
        struct FruitSpec
        {
            const char* file;
            const void* data;
            std::size_t size;
        };

        const std::array<FruitSpec, static_cast<std::size_t>(MarbleColor::Count)> fruitSpecs = {{
            { "fruit_apple_12x12.png",      embedded::k_fruit_apple.data(),      embedded::k_fruit_apple.size()      },
            { "fruit_blueberry_12x12.png",  embedded::k_fruit_blueberry.data(),  embedded::k_fruit_blueberry.size()  },
            { "fruit_watermelon_12x12.png", embedded::k_fruit_watermelon.data(), embedded::k_fruit_watermelon.size() },
            { "fruit_lemon_12x12.png",      embedded::k_fruit_lemon.data(),      embedded::k_fruit_lemon.size()      },
            { "fruit_plum_12x12.png",       embedded::k_fruit_plum.data(),       embedded::k_fruit_plum.size()       },
            { "fruit_orange_12x12.png",     embedded::k_fruit_orange.data(),     embedded::k_fruit_orange.size()     }
        }};

        for (std::size_t i = 0; i < fruitSpecs.size(); ++i)
        {
            if (!loadCrispTexture(marbleTextures[i], fruitSpecs[i].file, fruitSpecs[i].data, fruitSpecs[i].size))
                return false;
        }

        if (!loadCrispTexture(fruitsRollSheetTexture, "fruits_roll_sheet.png",
                              embedded::k_fruits_roll_sheet.data(), embedded::k_fruits_roll_sheet.size()))
            return false;

        if (!loadCrispTexture(shooterSheetTexture, "anim_shoot_spritesheet.png",
                              embedded::k_shooter_sheet.data(), embedded::k_shooter_sheet.size()))
            return false;

        if (!loadCrispTexture(basketProgressTexture, "basket_progress_sheet.png",
                              embedded::k_basket_progress.data(), embedded::k_basket_progress.size()))
            return false;

        if (!loadCrispTexture(themeBackgroundTexture, "zuma_grass_theme_960x720.png",
                              embedded::k_grass_theme_bg.data(), embedded::k_grass_theme_bg.size()))
            return false;

        // Crop a clean 60x60 pure grass tile from (390, 270) of zuma_grass_theme_960x720.png
        const auto themePath = resolveAssetFile("zuma_grass_theme_960x720.png");
        const sf::IntRect tileRect({ 390, 270 }, { 60, 60 });
        const bool tileLoaded = std::filesystem::exists(themePath)
            ? grassTileTexture.loadFromFile(themePath, false, tileRect)
            : grassTileTexture.loadFromMemory(embedded::k_grass_theme_bg.data(), embedded::k_grass_theme_bg.size(), false, tileRect);
        if (tileLoaded)
        {
            grassTileTexture.setSmooth(false);
            grassTileTexture.setRepeated(true);
        }

        const std::array<std::filesystem::path, 3> fontCandidates = {
            resolveAssetFile("font.ttf"),
            std::filesystem::path("C:/Windows/Fonts/segoeui.ttf"),
            std::filesystem::path("C:/Windows/Fonts/arial.ttf")
        };

        for (const auto& fpath : fontCandidates)
        {
            if (std::filesystem::exists(fpath) && font.openFromFile(fpath))
            {
                fontLoaded = true;
                break;
            }
        }

        // Playful rounded display face for the fruit wordmark
        const std::array<std::filesystem::path, 3> titleCandidates = {
            resolveAssetFile("fruit_title.ttf"),
            resolveAssetFile("font.ttf"),
            std::filesystem::path("C:/Windows/Fonts/segoeui.ttf")
        };

        for (const auto& fpath : titleCandidates)
        {
            if (std::filesystem::exists(fpath) && titleFont.openFromFile(fpath))
            {
                titleFontLoaded = true;
                break;
            }
        }

        return true;
    }

    const sf::Texture& Assets::getMarbleTexture(MarbleColor color) const
    {
        const auto idx = static_cast<std::size_t>(color);
        return marbleTextures[idx < marbleTextures.size() ? idx : 0];
    }

    void drawMarbleSprite(sf::RenderTarget& target,
                          const Assets& assets,
                          sf::Vector2f pos,
                          MarbleColor color,
                          float scale,
                          float spinDeg,
                          bool withShadow)
    {
        if (withShadow)
            drawMarbleShadow(target, pos, scale);

        const float effectiveScale = MARBLE_SPRITE_SCALE * scale;
        const sf::Texture& tex = assets.getMarbleTexture(color);
        sf::Sprite sprite(tex);
        const sf::Vector2u size = tex.getSize();
        sprite.setOrigin({ static_cast<float>(size.x) * 0.5f, static_cast<float>(size.y) * 0.5f });
        sprite.setPosition(pos);
        sprite.setScale({ effectiveScale, effectiveScale });
        sprite.setRotation(sf::degrees(spinDeg));
        target.draw(sprite);
    }

    void drawRollingFruitSprite(sf::RenderTarget& target,
                                const Assets& assets,
                                sf::Vector2f pos,
                                MarbleColor color,
                                float distanceTraveledPx,
                                sf::Vector2f moveDir,
                                float scale,
                                bool withShadow)
    {
        if (withShadow)
            drawMarbleShadow(target, pos, scale);

        // Compute exact non-slipping spherical roll phase in [0, 1) from arc length traveled
        float phase = std::fmod(distanceTraveledPx / kFruitCircumferencePx, 1.f);
        if (phase < 0.f)
            phase += 1.f;

        const int frameCol = static_cast<int>(phase * static_cast<float>(kRollFrameCount)) % kRollFrameCount;
        const int fruitRow = static_cast<int>(color);

        const sf::IntRect frameRect({ frameCol * kFruitCellSize, fruitRow * kFruitCellSize },
                                    { kFruitCellSize, kFruitCellSize });

        sf::Sprite sprite(assets.fruitsRollSheetTexture, frameRect);
        sprite.setOrigin({ static_cast<float>(kFruitCellSize) * 0.5f,
                           static_cast<float>(kFruitCellSize) * 0.5f });
        sprite.setPosition(pos);

        const float effectiveScale = MARBLE_SPRITE_SCALE * scale;
        sprite.setScale({ effectiveScale, effectiveScale });

        // Align rolling axis (+X in sheet) smoothly with the movement tangent
        const sf::Vector2f dir = normalizeSafe(moveDir);
        const float angleDeg = std::atan2(dir.y, dir.x) * (180.f / 3.14159265f);
        sprite.setRotation(sf::degrees(angleDeg));

        target.draw(sprite);
    }
}
