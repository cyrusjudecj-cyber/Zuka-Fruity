#pragma once

#include "Assets.hpp"
#include "Constants.hpp"
#include <SFML/Graphics.hpp>
#include <vector>

namespace zuma
{
    struct PathSample
    {
        sf::Vector2f position;
        sf::Vector2f tangent;
    };

    /// Arc-length parameterized spline/polyline track with prebuilt stone geometry.
    class Path
    {
    public:
        /// Builds a track from a smooth Catmull-Rom spline through the given control points.
        void buildCatmullRom(const std::vector<sf::Vector2f>& controlPoints,
                             bool useThemeBackground,
                             sf::Vector2f frogPos = {});

        /// Builds a track from straight segments joined by circular corner arcs (ideal for pixel-art Level 1).
        void buildRoundedPolyline(const std::vector<sf::Vector2f>& waypoints,
                                  float cornerRadius,
                                  bool useThemeBackground,
                                  sf::Vector2f frogPos = {});

        /// Samples world position and unit tangent at arc length s in [0, totalLength()].
        PathSample sample(float s) const;

        float totalLength() const { return m_totalLength; }
        sf::Vector2f startPos() const { return m_samples.empty() ? sf::Vector2f{} : m_samples.front().pos; }
        sf::Vector2f endPos() const { return m_samples.empty() ? sf::Vector2f{} : m_samples.back().pos; }

        void drawBackgroundAndTrack(sf::RenderTarget& target,
                                    const Assets& assets,
                                    sf::Vector2f frogPos,
                                    float dangerRatio,
                                    float elapsedSec) const;

    private:
        struct SamplePoint
        {
            sf::Vector2f pos;
            sf::Vector2f tangent;
            float s = 0.f;
        };

        void finalizeSamples(const std::vector<sf::Vector2f>& rawPoints,
                             bool useThemeBackground,
                             sf::Vector2f frogPos);
        sf::VertexArray buildRibbon(float halfWidth, sf::Color color) const;

        std::vector<SamplePoint> m_samples;
        float m_totalLength = 0.f;
        bool m_useThemeBackground = false;

        sf::VertexArray m_shadowStrip{ sf::PrimitiveType::TriangleStrip };
        sf::VertexArray m_highlightStrip{ sf::PrimitiveType::TriangleStrip };
        sf::VertexArray m_bevelStrip{ sf::PrimitiveType::TriangleStrip };
        sf::VertexArray m_rimStrip{ sf::PrimitiveType::TriangleStrip };
        sf::VertexArray m_grooveStrip{ sf::PrimitiveType::TriangleStrip };
        sf::VertexArray m_dotQuads{ sf::PrimitiveType::Triangles };
        sf::VertexArray m_flowerQuads{ sf::PrimitiveType::Triangles };
    };
}
