#include "raytracing/geometry/forms/landscape/generate_landscape.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/landscape/RiverErosion.h"
#include "raytracing/geometry/forms/landscape/level_clearings.h"
#include "raytracing/geometry/forms/landscape/raise_relief.h"

#include <cmath>
#include <limits>

namespace raytracer
{
    namespace
    {
        // How many steps the rivers take: each finds its way anew. Their valleys stand after 12, also where little of
        // the relief is left, and change little from there on (their heights by 1 % to 24 steps)
        constexpr int Steps = 12;

        [[nodiscard]] Float steepestSlope(const Float degrees) noexcept
        {
            return degrees < static_cast<Float>(90)
                       ? static_cast<Float>(std::tan(max(degrees, Zero<Float>()) * Pi<Float_64>() / 180.0))
                       : std::numeric_limits<Float>::infinity();
        }
    }

    HeightGrid generateGround(const LandscapeParameters& parameters)
    {
        const auto cells = clamp(parameters.resolution, One<UInt_32>(), LandscapeParameters::MaxResolution);
        const auto steepest = steepestSlope(parameters.steepest);
        auto relief = raiseRelief(parameters, cells);
        if (!(parameters.erosion > Zero<Float>()) && steepest == std::numeric_limits<Float>::infinity())
        {
            return relief;
        }
        HeightGrid ground(parameters.size, cells);
        RiverErosion rivers(ground);
        constexpr auto time = static_cast<Float>(1.0 / Steps);
        for (auto step = 0; step < Steps; ++step)
        {
            rivers.step(ground, relief, time, max(parameters.erosion, Zero<Float>()) * time, steepest);
        }
        return ground;
    }

    HeightGrid generateLandscape(const LandscapeParameters& parameters)
    {
        auto ground = generateGround(parameters);
        levelClearings(ground, parameters.clearings);
        return ground;
    }
}
