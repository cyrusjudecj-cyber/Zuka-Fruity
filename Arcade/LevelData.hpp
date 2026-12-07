#pragma once

#include "Path.hpp"
#include <SFML/System/Vector2.hpp>
#include <string>
#include <vector>

namespace zuma
{
    struct LevelConfig
    {
        std::string name;
        std::vector<sf::Vector2f> points;
        sf::Vector2f frogPos;
        int numColors = 4;
        float pushSpeed = 50.f;
        int initialRushCount = 20;
        int totalMarblesToSpawn = 45;
        bool useThemeTrack = false;
        float cornerRadius = 70.f;
    };

    const std::vector<LevelConfig>& getAllLevels();
    void buildLevelPath(const LevelConfig& level, Path& outPath);
}
