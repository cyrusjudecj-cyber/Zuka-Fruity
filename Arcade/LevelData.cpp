#include "LevelData.hpp"

namespace zuma
{
    const std::vector<LevelConfig>& getAllLevels()
    {
        static const std::vector<LevelConfig> kLevels = {
            // Level 1: Pixel-aligned to Assets/zuma_grass_theme_960x720.png
            {
                "Meadow Spiral",
                {
                    { 879.f, 720.f },
                    { 879.f, 75.f  },
                    { 75.f,  75.f  },
                    { 75.f,  627.f },
                    { 672.f, 627.f },
                    { 675.f, 446.f }
                },
                { 453.f, 417.f },
                4,
                48.f,
                20,
                45,
                true,
                72.f
            },

            // Level 2: Orchard Serpents
            {
                "Orchard Serpents",
                {
                    { 75.f,  70.f  },
                    { 295.f, 140.f },
                    { 545.f, 75.f  },
                    { 835.f, 130.f },
                    { 880.f, 310.f },
                    { 845.f, 520.f },
                    { 660.f, 630.f },
                    { 440.f, 560.f },
                    { 210.f, 625.f },
                    { 95.f,  495.f },
                    { 120.f, 300.f },
                    { 265.f, 225.f },
                    { 315.f, 385.f },
                    { 235.f, 470.f }
                },
                { 500.f, 360.f },
                4,
                54.f,
                22,
                55,
                false,
                0.f
            },

            // Level 3: Sunlit Clearing
            {
                "Sunlit Clearing",
                {
                    { 80.f,  665.f },
                    { 80.f,  360.f },
                    { 100.f, 110.f },
                    { 480.f, 75.f  },
                    { 855.f, 115.f },
                    { 880.f, 360.f },
                    { 850.f, 605.f },
                    { 490.f, 640.f },
                    { 210.f, 585.f },
                    { 205.f, 355.f },
                    { 245.f, 195.f },
                    { 495.f, 175.f },
                    { 740.f, 210.f },
                    { 755.f, 380.f },
                    { 705.f, 515.f },
                    { 495.f, 525.f },
                    { 330.f, 480.f }
                },
                { 495.f, 355.f },
                5,
                58.f,
                24,
                65,
                false,
                0.f
            },

            // Level 4: Clover Meadow
            {
                "Clover Meadow",
                {
                    { 480.f, 45.f  },
                    { 780.f, 80.f  },
                    { 875.f, 240.f },
                    { 780.f, 360.f },
                    { 875.f, 485.f },
                    { 780.f, 640.f },
                    { 480.f, 600.f },
                    { 180.f, 640.f },
                    { 85.f,  485.f },
                    { 180.f, 360.f },
                    { 85.f,  240.f },
                    { 180.f, 80.f  },
                    { 330.f, 165.f },
                    { 305.f, 275.f }
                },
                { 480.f, 360.f },
                5,
                62.f,
                26,
                75,
                false,
                0.f
            },

            // Level 5: Harvest Vortex (all 6 fruits)
            {
                "Harvest Vortex",
                {
                    { 890.f, 50.f  },
                    { 890.f, 635.f },
                    { 480.f, 655.f },
                    { 80.f,  625.f },
                    { 80.f,  100.f },
                    { 480.f, 75.f  },
                    { 775.f, 115.f },
                    { 775.f, 525.f },
                    { 480.f, 545.f },
                    { 195.f, 515.f },
                    { 195.f, 210.f },
                    { 480.f, 190.f },
                    { 655.f, 225.f },
                    { 655.f, 420.f },
                    { 565.f, 445.f }
                },
                { 430.f, 360.f },
                6,
                68.f,
                28,
                90,
                false,
                0.f
            }
        };

        return kLevels;
    }

    void buildLevelPath(const LevelConfig& level, Path& outPath)
    {
        if (level.useThemeTrack)
            outPath.buildRoundedPolyline(level.points, level.cornerRadius, true, level.frogPos);
        else
            outPath.buildCatmullRom(level.points, false, level.frogPos);
    }
}
