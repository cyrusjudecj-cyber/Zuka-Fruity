#pragma once

#include "Assets.hpp"
#include "Constants.hpp"
#include "LevelData.hpp"
#include "Path.hpp"
#include <SFML/Graphics.hpp>
#include <vector>

namespace zuma
{
    struct PopEvent
    {
        sf::Vector2f position;
        MarbleColor color;
    };

    struct ChainStepResult
    {
        int pointsScored = 0;
        int comboTriggered = 0;
        bool shotHit = false;    // a shot-inserted fruit was part of a cleared run
        bool shotMissed = false; // a shot-inserted fruit settled without clearing anything
        sf::Vector2f comboCenter;
        std::vector<PopEvent> pops;
        bool reachedEnd = false;
        bool allCleared = false;
    };

    class MarbleChain
    {
    public:
        void init(const Path& path, const LevelConfig& level);

        ChainStepResult update(float dt, bool allowSpawn);

        /// Tests projectile collision against the chain and inserts it if hit.
        bool tryInsertProjectile(sf::Vector2f projPos, MarbleColor color);

        std::vector<MarbleColor> getActiveColors() const;
        float dangerRatio() const;
        float progressRatio() const;

        /// Fraction of this stage's fruit permanently cleared (popped), 0 at stage start, 1 when empty.
        float resolvedRatio() const;
        bool isSpawningComplete() const { return m_spawnedCount >= m_totalToSpawn; }
        int spawnedCount() const { return m_spawnedCount; }
        int totalToSpawn() const { return m_totalToSpawn; }
        std::size_t activeMarbleCount() const { return m_marbles.size(); }

        void draw(sf::RenderTarget& target, const Assets& assets) const;

    private:
        struct Marble
        {
            MarbleColor color = MarbleColor::Red;
            float s = 0.f;
            float spinDeg = 0.f;
            float insertTimer = 0.f;
            sf::Vector2f insertStartPos;
            bool pendingMatch = false;
            bool countsForProgress = true;  // false for fruit the player shoots in
            bool fromShot = false;          // true for fruit the player shoots in
        };

        MarbleColor pickNextSpawnColor();
        void resolveForwardOverlaps(std::size_t startIdx);
        void resolveMatchesAt(std::size_t index, int comboStep, ChainStepResult& outResult);
        bool hasAttractingGap() const;

        const Path* m_path = nullptr;
        std::vector<Marble> m_marbles;
        int m_numColors = 4;
        float m_pushSpeed = 50.f;
        int m_initialRushCount = 20;
        int m_totalToSpawn = 45;
        int m_spawnedCount = 0;
        int m_resolvedCount = 0;
        int m_chainCombo = 0;

        MarbleColor m_lastSpawnColor = MarbleColor::Red;
        int m_consecutiveSpawnRun = 0;
    };
}
