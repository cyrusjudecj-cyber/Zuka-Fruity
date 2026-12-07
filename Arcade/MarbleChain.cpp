    #include "MarbleChain.hpp"
#include <algorithm>
#include <array>
#include <random>

namespace zuma
{
    namespace
    {
        std::mt19937& rng()
        {
            static std::mt19937 gen(std::random_device{}());
            return gen;
        }
    }

    void MarbleChain::init(const Path& path, const LevelConfig& level)
    {
        m_path = &path;
        m_marbles.clear();
        m_numColors = std::clamp(level.numColors, 3, static_cast<int>(MarbleColor::Count));
        m_pushSpeed = level.pushSpeed;
        m_initialRushCount = level.initialRushCount;
        m_totalToSpawn = level.totalMarblesToSpawn;
        m_spawnedCount = 0;
        m_resolvedCount = 0;
        m_chainCombo = 0;
        m_consecutiveSpawnRun = 0;
        m_lastSpawnColor = MarbleColor::Red;
    }

    MarbleColor MarbleChain::pickNextSpawnColor()
    {
        std::uniform_int_distribution<int> colorDist(0, m_numColors - 1);
        std::uniform_real_distribution<float> chanceDist(0.f, 1.f);

        // Gently favor pairs (never 3 in a row) so natural Zuma clusters appear without auto-popping.
        if (m_spawnedCount > 0 && m_consecutiveSpawnRun < 2 && chanceDist(rng()) < 0.36f)
        {
            ++m_consecutiveSpawnRun;
            return m_lastSpawnColor;
        }

        MarbleColor chosen = static_cast<MarbleColor>(colorDist(rng()));
        if (m_consecutiveSpawnRun >= 2)
        {
            while (chosen == m_lastSpawnColor)
                chosen = static_cast<MarbleColor>(colorDist(rng()));
        }

        if (chosen == m_lastSpawnColor)
            ++m_consecutiveSpawnRun;
        else
            m_consecutiveSpawnRun = 1;

        m_lastSpawnColor = chosen;
        return chosen;
    }

    void MarbleChain::resolveForwardOverlaps(std::size_t startIdx)
    {
        for (std::size_t i = startIdx + 1; i < m_marbles.size(); ++i)
        {
            if (m_marbles[i].s < m_marbles[i - 1].s + MARBLE_DIAMETER)
                m_marbles[i].s = m_marbles[i - 1].s + MARBLE_DIAMETER;
            else
                break;
        }
    }

    bool MarbleChain::hasAttractingGap() const
    {
        for (std::size_t i = 1; i < m_marbles.size(); ++i)
        {
            if (m_marbles[i].s - m_marbles[i - 1].s > MARBLE_DIAMETER + 0.5f &&
                m_marbles[i].color == m_marbles[i - 1].color)
            {
                return true;
            }
        }
        return false;
    }

    void MarbleChain::resolveMatchesAt(std::size_t index, int comboStep, ChainStepResult& outResult)
    {
        if (index >= m_marbles.size())
            return;

        const MarbleColor target = m_marbles[index].color;
        std::size_t left = index;
        std::size_t right = index;

        while (left > 0 &&
               m_marbles[left - 1].color == target &&
               (m_marbles[left].s - m_marbles[left - 1].s) <= MARBLE_DIAMETER + 1.5f)
        {
            --left;
        }

        while (right + 1 < m_marbles.size() &&
               m_marbles[right + 1].color == target &&
               (m_marbles[right + 1].s - m_marbles[right].s) <= MARBLE_DIAMETER + 1.5f)
        {
            ++right;
        }

        const std::size_t runLen = right - left + 1;
        if (runLen < 3)
            return;

        sf::Vector2f centerSum{};
        for (std::size_t i = left; i <= right; ++i)
        {
            const sf::Vector2f pos = m_path->sample(m_marbles[i].s).position;
            outResult.pops.push_back({ pos, m_marbles[i].color });
            centerSum += pos;
        }

        const int pts = static_cast<int>(runLen) * 100 * comboStep;
        outResult.pointsScored += pts;
        outResult.comboTriggered = std::max(outResult.comboTriggered, comboStep);
        outResult.comboCenter = centerSum / static_cast<float>(runLen);

        for (std::size_t i = left; i <= right; ++i)
        {
            if (m_marbles[i].countsForProgress)
                ++m_resolvedCount;
            if (m_marbles[i].fromShot)
                outResult.shotHit = true;
        }

        m_marbles.erase(m_marbles.begin() + static_cast<std::ptrdiff_t>(left),
                        m_marbles.begin() + static_cast<std::ptrdiff_t>(right + 1));

        m_chainCombo = std::max(m_chainCombo, comboStep);
    }

    ChainStepResult MarbleChain::update(float dt, bool allowSpawn)
    {
        ChainStepResult result;
        if (!m_path)
            return result;

        // 1. Spawn initial marble or push backmost segment forward
        const float activeSpeed = (m_spawnedCount < m_initialRushCount)
            ? m_pushSpeed * RUSH_MULTIPLIER
            : m_pushSpeed;

        if (m_marbles.empty())
        {
            if (allowSpawn && m_spawnedCount < m_totalToSpawn)
            {
                m_marbles.push_back({ pickNextSpawnColor(), 0.f, 0.f, 0.f, {}, false });
                ++m_spawnedCount;
            }
        }
        else
        {
            const float prevFrontS = m_marbles.front().s;
            m_marbles.front().s += activeSpeed * dt;
            const float moved = m_marbles.front().s - prevFrontS;
            m_marbles.front().spinDeg += moved * 2.5f;

            // Update spin for marbles in the backmost pushed segment
            for (std::size_t i = 1; i < m_marbles.size(); ++i)
            {
                if (m_marbles[i].s <= m_marbles[i - 1].s + MARBLE_DIAMETER)
                    m_marbles[i].spinDeg += moved * 2.5f;
                else
                    break;
            }
            resolveForwardOverlaps(0);

            // Spawn trailing marbles whenever room opens at the portal
            while (allowSpawn &&
                   m_spawnedCount < m_totalToSpawn &&
                   !m_marbles.empty() &&
                   m_marbles.front().s >= MARBLE_DIAMETER)
            {
                const float newS = m_marbles.front().s - MARBLE_DIAMETER;
                m_marbles.insert(m_marbles.begin(), { pickNextSpawnColor(), newS, 0.f, 0.f, {}, false });
                ++m_spawnedCount;
            }
        }

        // 2. Magnetic rollback across matching-color gaps
        for (std::size_t i = 1; i < m_marbles.size(); ++i)
        {
            const float gap = m_marbles[i].s - m_marbles[i - 1].s;
            if (gap > MARBLE_DIAMETER + 0.5f && m_marbles[i].color == m_marbles[i - 1].color)
            {
                // Find the end of the contiguous segment starting at i
                std::size_t segEnd = i;
                while (segEnd + 1 < m_marbles.size() &&
                       (m_marbles[segEnd + 1].s - m_marbles[segEnd].s) <= MARBLE_DIAMETER + 0.5f)
                {
                    ++segEnd;
                }

                const float maxPull = gap - MARBLE_DIAMETER;
                const float pull = std::min(ROLLBACK_SPEED * dt, maxPull);

                for (std::size_t k = i; k <= segEnd; ++k)
                {
                    m_marbles[k].s -= pull;
                    m_marbles[k].spinDeg -= pull * 3.f;
                }

                if (m_marbles[i].s - m_marbles[i - 1].s <= MARBLE_DIAMETER + 0.5f)
                {
                    m_marbles[i].s = m_marbles[i - 1].s + MARBLE_DIAMETER;
                    resolveForwardOverlaps(i);
                    resolveMatchesAt(i, m_chainCombo + 1, result);
                }
                break; // Handle one rollback pop cleanly per frame
            }
        }

        // 3. Tick insertion slide animations and trigger pending match checks once settled
        bool anyPending = false;
        for (std::size_t i = 0; i < m_marbles.size(); ++i)
        {
            if (m_marbles[i].insertTimer > 0.f)
            {
                m_marbles[i].insertTimer = std::max(0.f, m_marbles[i].insertTimer - dt);
            }

            if (m_marbles[i].pendingMatch)
            {
                if (m_marbles[i].insertTimer <= 0.f)
                {
                    m_marbles[i].pendingMatch = false;
                    const std::size_t popsBefore = result.pops.size();
                    resolveMatchesAt(i, 1, result);
                    if (result.pops.size() == popsBefore)
                        result.shotMissed = true;
                    anyPending = true;
                    break;
                }
                anyPending = true;
            }
        }

        if (!anyPending && !hasAttractingGap())
            m_chainCombo = 0;

        result.reachedEnd = !m_marbles.empty() && (m_marbles.back().s >= m_path->totalLength());
        result.allCleared = (m_spawnedCount >= m_totalToSpawn) && m_marbles.empty();
        return result;
    }

    bool MarbleChain::tryInsertProjectile(sf::Vector2f projPos, MarbleColor color)
    {
        if (!m_path || m_marbles.empty())
            return false;

        std::size_t bestIdx = m_marbles.size();
        float bestDistSq = MARBLE_DIAMETER * MARBLE_DIAMETER;

        for (std::size_t i = 0; i < m_marbles.size(); ++i)
        {
            const sf::Vector2f pos = m_path->sample(m_marbles[i].s).position;
            const float dSq = vecLengthSq(projPos - pos);
            if (dSq <= bestDistSq)
            {
                bestDistSq = dSq;
                bestIdx = i;
            }
        }

        if (bestIdx >= m_marbles.size())
            return false;

        const PathSample hitSample = m_path->sample(m_marbles[bestIdx].s);
        const sf::Vector2f delta = projPos - hitSample.position;
        const bool ahead = (delta.x * hitSample.tangent.x + delta.y * hitSample.tangent.y) >= 0.f;

        std::size_t insertIdx = ahead ? (bestIdx + 1) : bestIdx;
        float insertS = m_marbles[bestIdx].s;

        if (ahead)
        {
            insertS = m_marbles[bestIdx].s + MARBLE_DIAMETER;
        }
        else if (bestIdx == 0 && m_marbles[0].s >= MARBLE_DIAMETER)
        {
            insertS = m_marbles[0].s - MARBLE_DIAMETER;
        }
        else if (bestIdx > 0 && (m_marbles[bestIdx].s - m_marbles[bestIdx - 1].s) >= MARBLE_DIAMETER * 2.f)
        {
            insertS = m_marbles[bestIdx].s - MARBLE_DIAMETER;
        }

        Marble inserted;
        inserted.color = color;
        inserted.s = insertS;
        inserted.insertTimer = INSERT_ANIM_TIME;
        inserted.insertStartPos = projPos;
        inserted.pendingMatch = true;
        inserted.countsForProgress = false;
        inserted.fromShot = true;

        m_marbles.insert(m_marbles.begin() + static_cast<std::ptrdiff_t>(insertIdx), inserted);
        resolveForwardOverlaps(insertIdx);
        return true;
    }

    std::vector<MarbleColor> MarbleChain::getActiveColors() const
    {
        std::array<bool, static_cast<std::size_t>(MarbleColor::Count)> seen{};
        std::vector<MarbleColor> active;
        for (const auto& m : m_marbles)
        {
            const auto idx = static_cast<std::size_t>(m.color);
            if (idx < seen.size() && !seen[idx])
            {
                seen[idx] = true;
                active.push_back(m.color);
            }
        }
        return active;
    }

    float MarbleChain::dangerRatio() const
    {
        if (!m_path || m_marbles.empty() || m_path->totalLength() <= 1.f)
            return 0.f;

        const float ratio = m_marbles.back().s / m_path->totalLength();
        if (ratio < DANGER_RATIO)
            return 0.f;

        return std::clamp((ratio - DANGER_RATIO) / (1.f - DANGER_RATIO), 0.f, 1.f);
    }

    float MarbleChain::progressRatio() const
    {
        if (m_totalToSpawn <= 0)
            return 1.f;
        return std::clamp(static_cast<float>(m_spawnedCount) / static_cast<float>(m_totalToSpawn), 0.f, 1.f);
    }

    float MarbleChain::resolvedRatio() const
    {
        if (m_totalToSpawn <= 0)
            return 1.f;

        return std::clamp(static_cast<float>(m_resolvedCount) / static_cast<float>(m_totalToSpawn), 0.f, 1.f);
    }

    void MarbleChain::draw(sf::RenderTarget& target, const Assets& assets) const
    {
        if (!m_path)
            return;

        for (const auto& m : m_marbles)
        {
            const PathSample samplePt = m_path->sample(m.s);
            sf::Vector2f pos = samplePt.position;
            sf::Vector2f rollDir = samplePt.tangent;

            if (m.insertTimer > 0.f)
            {
                const float t = 1.f - (m.insertTimer / INSERT_ANIM_TIME);
                pos = m.insertStartPos + (samplePt.position - m.insertStartPos) * t;
                rollDir = normalizeSafe(samplePt.position - m.insertStartPos, samplePt.tangent);
            }

            drawRollingFruitSprite(target, assets, pos, m.color, m.s, rollDir, 1.f, true);
        }
    }
}
