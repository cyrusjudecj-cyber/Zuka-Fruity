#include "Path.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace zuma
{
    namespace
    {
        sf::Vector2f catmullRom(sf::Vector2f p0, sf::Vector2f p1, sf::Vector2f p2, sf::Vector2f p3, float t)
        {
            const float t2 = t * t;
            const float t3 = t2 * t;
            return 0.5f * ((2.f * p1) +
                           (-p0 + p2) * t +
                           (2.f * p0 - 5.f * p1 + 4.f * p2 - p3) * t2 +
                           (-p0 + 3.f * p1 - 3.f * p2 + p3) * t3);
        }

        /// Appends a solid axis-aligned square (two triangles) to a vertex array.
        void appendSquare(sf::VertexArray& arr, sf::Vector2f center, float halfSize, sf::Color color)
        {
            const float l = center.x - halfSize;
            const float t = center.y - halfSize;
            const float r = center.x + halfSize;
            const float b = center.y + halfSize;
            arr.append(sf::Vertex{ { l, t }, color });
            arr.append(sf::Vertex{ { r, t }, color });
            arr.append(sf::Vertex{ { r, b }, color });
            arr.append(sf::Vertex{ { l, t }, color });
            arr.append(sf::Vertex{ { r, b }, color });
            arr.append(sf::Vertex{ { l, b }, color });
        }
    }

    void Path::buildCatmullRom(const std::vector<sf::Vector2f>& controlPoints,
                               bool useThemeBackground,
                               sf::Vector2f frogPos)
    {
        if (controlPoints.size() < 2)
            return;

        std::vector<sf::Vector2f> pts;
        pts.reserve(controlPoints.size() + 2);
        pts.push_back(controlPoints.front() + (controlPoints.front() - controlPoints[1]));
        pts.insert(pts.end(), controlPoints.begin(), controlPoints.end());
        pts.push_back(controlPoints.back() + (controlPoints.back() - controlPoints[controlPoints.size() - 2]));

        constexpr int kStepsPerSeg = 28;
        std::vector<sf::Vector2f> raw;
        raw.reserve((pts.size() - 3) * kStepsPerSeg + 1);

        for (std::size_t i = 0; i + 3 < pts.size(); ++i)
        {
            for (int step = 0; step < kStepsPerSeg; ++step)
            {
                const float t = static_cast<float>(step) / static_cast<float>(kStepsPerSeg);
                raw.push_back(catmullRom(pts[i], pts[i + 1], pts[i + 2], pts[i + 3], t));
            }
        }
        raw.push_back(controlPoints.back());

        finalizeSamples(raw, useThemeBackground, frogPos);
    }

    void Path::buildRoundedPolyline(const std::vector<sf::Vector2f>& waypoints,
                                    float cornerRadius,
                                    bool useThemeBackground,
                                    sf::Vector2f frogPos)
    {
        if (waypoints.size() < 2)
            return;

        std::vector<sf::Vector2f> raw;
        raw.push_back(waypoints.front());

        auto pushSegment = [&raw](sf::Vector2f a, sf::Vector2f b)
        {
            const float dist = vecLength(b - a);
            const int steps = std::max(1, static_cast<int>(std::ceil(dist / 6.f)));
            for (int i = 1; i <= steps; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(steps);
                raw.push_back(a + (b - a) * t);
            }
        };

        sf::Vector2f cursor = waypoints.front();
        for (std::size_t i = 1; i + 1 < waypoints.size(); ++i)
        {
            const sf::Vector2f prev = waypoints[i - 1];
            const sf::Vector2f curr = waypoints[i];
            const sf::Vector2f next = waypoints[i + 1];

            const sf::Vector2f inVec = curr - prev;
            const sf::Vector2f outVec = next - curr;
            const float inLen = vecLength(inVec);
            const float outLen = vecLength(outVec);
            const sf::Vector2f dirIn = normalizeSafe(inVec);
            const sf::Vector2f dirOut = normalizeSafe(outVec);

            const float r = std::min({ cornerRadius, inLen * 0.45f, outLen * 0.45f });
            const sf::Vector2f arcStart = curr - dirIn * r;
            const sf::Vector2f arcEnd = curr + dirOut * r;

            pushSegment(cursor, arcStart);

            constexpr int kArcSteps = 16;
            for (int k = 1; k <= kArcSteps; ++k)
            {
                const float t = static_cast<float>(k) / static_cast<float>(kArcSteps);
                const float u = 1.f - t;
                const sf::Vector2f p = u * u * arcStart + 2.f * u * t * curr + t * t * arcEnd;
                raw.push_back(p);
            }
            cursor = arcEnd;
        }

        pushSegment(cursor, waypoints.back());
        finalizeSamples(raw, useThemeBackground, frogPos);
    }

    void Path::finalizeSamples(const std::vector<sf::Vector2f>& rawPoints,
                               bool useThemeBackground,
                               sf::Vector2f frogPos)
    {
        m_useThemeBackground = useThemeBackground;
        m_samples.clear();
        m_dotQuads.clear();
        m_flowerQuads.clear();

        if (rawPoints.size() < 2)
            return;

        m_samples.reserve(rawPoints.size());
        float accum = 0.f;
        for (std::size_t i = 0; i < rawPoints.size(); ++i)
        {
            if (i > 0)
            {
                const float seg = vecLength(rawPoints[i] - rawPoints[i - 1]);
                if (seg < 1e-4f)
                    continue;
                accum += seg;
            }
            m_samples.push_back({ rawPoints[i], { 1.f, 0.f }, accum });
        }

        m_totalLength = m_samples.empty() ? 0.f : m_samples.back().s;

        for (std::size_t i = 0; i < m_samples.size(); ++i)
        {
            const std::size_t prevIdx = (i == 0) ? 0 : i - 1;
            const std::size_t nextIdx = (i + 1 >= m_samples.size()) ? m_samples.size() - 1 : i + 1;
            m_samples[i].tangent = normalizeSafe(m_samples[nextIdx].pos - m_samples[prevIdx].pos);
        }

        if (!m_useThemeBackground)
        {
            // Dirt trail layers matching Assets/zuma_grass_theme_960x720.png
            m_shadowStrip    = buildRibbon(35.f, TRACK_OUTER_SHADOW);
            m_highlightStrip = buildRibbon(31.f, TRACK_HIGHLIGHT_EDGE);
            m_bevelStrip     = buildRibbon(28.f, TRACK_OUTER_BEVEL);
            m_rimStrip       = buildRibbon(25.f, TRACK_RIM_HIGHLIGHT);
            m_grooveStrip    = buildRibbon(21.f, TRACK_GROOVE_FLOOR);

            // Baked into one vertex array so the dots cost a single draw call per frame
            for (float d = 32.f; d < m_totalLength - 32.f; d += 44.f)
                appendSquare(m_dotQuads, sample(d).position, 3.f, sf::Color(112, 80, 46, 175));

            // Scatter deterministic meadow flowers off the dirt track
            const std::array<sf::Color, 5> flowerColors = {
                sf::Color(255, 245, 220),
                sf::Color(125, 195, 255),
                sf::Color(246, 152, 195),
                sf::Color(250, 178, 68),
                sf::Color(196, 132, 248)
            };

            std::uint32_t seed = static_cast<std::uint32_t>(m_totalLength) * 2654435761u + 17u;
            auto nextRand = [&seed]()
            {
                seed = seed * 1664525u + 1013904223u;
                return static_cast<float>((seed >> 16) & 0xFFFF) / 65535.f;
            };

            int flowerCount = 0;
            for (int attempt = 0; attempt < 90 && flowerCount < 26; ++attempt)
            {
                const sf::Vector2f candidate{
                    36.f + nextRand() * (PLAYFIELD_WIDTH - 72.f),
                    36.f + nextRand() * (PLAYFIELD_HEIGHT - 72.f)
                };

                if (vecLengthSq(candidate - frogPos) < 82.f * 82.f)
                    continue;

                bool clear = true;
                for (std::size_t i = 0; i < m_samples.size(); i += 3)
                {
                    if (vecLengthSq(candidate - m_samples[i].pos) < 52.f * 52.f)
                    {
                        clear = false;
                        break;
                    }
                }
                if (clear)
                {
                    const auto cIdx = static_cast<std::size_t>(nextRand() * flowerColors.size()) % flowerColors.size();
                    const sf::Color petal = flowerColors[cIdx];
                    appendSquare(m_flowerQuads, { candidate.x - 4.f, candidate.y }, 2.f, petal);
                    appendSquare(m_flowerQuads, { candidate.x + 4.f, candidate.y }, 2.f, petal);
                    appendSquare(m_flowerQuads, { candidate.x, candidate.y - 4.f }, 2.f, petal);
                    appendSquare(m_flowerQuads, { candidate.x, candidate.y + 4.f }, 2.f, petal);
                    appendSquare(m_flowerQuads, candidate, 2.f, sf::Color(248, 224, 92));
                    ++flowerCount;
                }
            }
        }
    }

    sf::VertexArray Path::buildRibbon(float halfWidth, sf::Color color) const
    {
        sf::VertexArray strip(sf::PrimitiveType::TriangleStrip, m_samples.size() * 2);
        for (std::size_t i = 0; i < m_samples.size(); ++i)
        {
            const sf::Vector2f n{ -m_samples[i].tangent.y, m_samples[i].tangent.x };
            strip[i * 2]     = sf::Vertex{ m_samples[i].pos + n * halfWidth, color };
            strip[i * 2 + 1] = sf::Vertex{ m_samples[i].pos - n * halfWidth, color };
        }
        return strip;
    }

    PathSample Path::sample(float s) const
    {
        if (m_samples.empty())
            return {};
        if (s <= 0.f)
            return { m_samples.front().pos, m_samples.front().tangent };
        if (s >= m_totalLength)
            return { m_samples.back().pos, m_samples.back().tangent };

        auto it = std::lower_bound(m_samples.begin(), m_samples.end(), s,
                                   [](const SamplePoint& sp, float val) { return sp.s < val; });
        if (it == m_samples.begin())
            return { it->pos, it->tangent };

        const SamplePoint& b = *it;
        const SamplePoint& a = *(it - 1);
        const float span = b.s - a.s;
        const float t = (span > 1e-5f) ? (s - a.s) / span : 0.f;

        return {
            a.pos + (b.pos - a.pos) * t,
            normalizeSafe(a.tangent + (b.tangent - a.tangent) * t)
        };
    }

    void Path::drawBackgroundAndTrack(sf::RenderTarget& target,
                                      const Assets& assets,
                                      sf::Vector2f frogPos,
                                      float dangerRatio,
                                      float elapsedSec) const
    {
        if (m_useThemeBackground)
        {
            sf::Sprite bg(assets.themeBackgroundTexture);
            target.draw(bg);
        }
        else
        {
            // Tiled meadow grass matching Level 1's pixel-art palette
            if (assets.grassTileTexture.getSize().x > 0)
            {
                sf::Sprite tiledBg(assets.grassTileTexture,
                                   sf::IntRect({ 0, 0 }, { static_cast<int>(PLAYFIELD_WIDTH), static_cast<int>(PLAYFIELD_HEIGHT) }));
                target.draw(tiledBg);
            }
            else
            {
                sf::RectangleShape bg({ PLAYFIELD_WIDTH, PLAYFIELD_HEIGHT });
                bg.setFillColor(GRASS_BG_COLOR);
                target.draw(bg);
            }

            // Wooden meadow frame border matching zuma_grass_theme_960x720.png
            sf::RectangleShape frame({ PLAYFIELD_WIDTH - 12.f, PLAYFIELD_HEIGHT - 12.f });
            frame.setPosition({ 6.f, 6.f });
            frame.setFillColor(sf::Color::Transparent);
            frame.setOutlineThickness(12.f);
            frame.setOutlineColor(TRACK_OUTER_BEVEL);
            target.draw(frame);

            // Pixel-style meadow flowers (pre-baked quads, one draw call)
            target.draw(m_flowerQuads);

            // Carved dirt trail layers
            target.draw(m_shadowStrip);
            target.draw(m_highlightStrip);
            target.draw(m_bevelStrip);
            target.draw(m_rimStrip);
            target.draw(m_grooveStrip);

            target.draw(m_dotQuads);

            // Spawn portal indicator
            const sf::Vector2f start = startPos();
            sf::CircleShape portalOuter(28.f);
            portalOuter.setOrigin({ 28.f, 28.f });
            portalOuter.setPosition(start);
            portalOuter.setFillColor(TRACK_OUTER_SHADOW);
            portalOuter.setOutlineThickness(4.f);
            portalOuter.setOutlineColor(TRACK_HIGHLIGHT_EDGE);
            target.draw(portalOuter);

            // Stone pedestal matching zuma_grass_theme_960x720.png
            sf::CircleShape pedOuter(63.f);
            pedOuter.setOrigin({ 63.f, 63.f });
            pedOuter.setPosition(frogPos);
            pedOuter.setFillColor(PEDESTAL_SHADOW);
            target.draw(pedOuter);

            sf::CircleShape pedLight(57.f);
            pedLight.setOrigin({ 57.f, 57.f });
            pedLight.setPosition(frogPos);
            pedLight.setFillColor(PEDESTAL_LIGHT);
            target.draw(pedLight);

            sf::CircleShape pedMid(48.f);
            pedMid.setOrigin({ 48.f, 48.f });
            pedMid.setPosition(frogPos);
            pedMid.setFillColor(PEDESTAL_MID);
            target.draw(pedMid);

            sf::CircleShape pedInner(40.f);
            pedInner.setOrigin({ 40.f, 40.f });
            pedInner.setPosition(frogPos);
            pedInner.setFillColor(PEDESTAL_INNER);
            target.draw(pedInner);

            // End fruit-basket pit
            const sf::Vector2f end = endPos();
            sf::CircleShape pitRim(38.f);
            pitRim.setOrigin({ 38.f, 38.f });
            pitRim.setPosition(end);
            pitRim.setFillColor(sf::Color(148, 152, 162));
            pitRim.setOutlineThickness(4.f);
            pitRim.setOutlineColor(sf::Color(48, 52, 60));
            target.draw(pitRim);

            sf::CircleShape pitHole(28.f);
            pitHole.setOrigin({ 28.f, 28.f });
            pitHole.setPosition(end);
            pitHole.setFillColor(sf::Color(26, 28, 34));
            target.draw(pitHole);
        }

        // Danger warning glow around the pit when fruits approach the end
        if (dangerRatio > 0.f)
        {
            const float pulse = 0.55f + 0.45f * std::sin(elapsedSec * 9.f);
            const auto alpha = static_cast<std::uint8_t>(std::clamp(dangerRatio * pulse * 195.f, 0.f, 215.f));
            sf::CircleShape dangerRing(44.f + pulse * 8.f);
            dangerRing.setOrigin({ dangerRing.getRadius(), dangerRing.getRadius() });
            dangerRing.setPosition(endPos());
            dangerRing.setFillColor(sf::Color(225, 40, 40, alpha / 3));
            dangerRing.setOutlineThickness(4.f);
            dangerRing.setOutlineColor(sf::Color(255, 72, 56, alpha));
            target.draw(dangerRing);
        }
    }
}
