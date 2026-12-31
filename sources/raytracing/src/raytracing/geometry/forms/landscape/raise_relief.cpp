#include "raytracing/geometry/forms/landscape/raise_relief.h"
#include "../../../../stdafx.h"

#include "raytracing/common/noise/OctaveNoise.h"

namespace raytracer
{
    namespace
    {
        // The octaves of the noise that pushes the hills about, and how large its features are, in hills: larger and
        // smoother than they are, or it draws the small hills out into streaks
        constexpr ASizeT WarpOctaves = 2;
        constexpr auto WarpSize = static_cast<Float>(1.5);

        // How uneven the coast is: the share by which the noise widens and narrows the slope towards the edges
        constexpr auto CoastShare = static_cast<Float>(1.2);

        // 0 at 0 and below, 1 from 1 on, level at both
        [[nodiscard]] Float smoothStep(const Float value) noexcept
        {
            const auto t = clamp(value, Zero<Float>(), One<Float>());
            return t * t * (static_cast<Float>(3) - Two<Float>() * t);
        }
    }

    HeightGrid raiseRelief(const LandscapeParameters& parameters, const UInt_32 cells)
    {
        HeightGrid grid(parameters.size, cells);
        const auto perFeature = One<Float>() / parameters.featureSize;
        const auto width = max(x(grid.getSpacing()), y(grid.getSpacing())) * perFeature;
        const auto warpWidth = width / WarpSize;
        const auto noiseOf = [&](const UInt_32 use, const ASizeT octaves, const Float gain, const NoiseShape shape)
        {
            return OctaveNoise(shading::deriveSeed(parameters.seed, use), octaves, gain, shape);
        };
        const auto smooth = noiseOf(0, OctaveNoise::MaxOctaves, parameters.roughness, NoiseShape::Smooth);
        const auto ridged = noiseOf(1, OctaveNoise::MaxOctaves, parameters.roughness, NoiseShape::Ridged);
        const auto warpX = noiseOf(2, WarpOctaves, Half<Float>(), NoiseShape::Smooth);
        const auto warpZ = noiseOf(3, WarpOctaves, Half<Float>(), NoiseShape::Smooth);
        const auto ridges = clamp(parameters.ridges, Zero<Float>(), One<Float>());
        // (the noise's two deviations are a half)
        const auto push = Float4(Two<Float>() * parameters.warp);
        const auto half = Half<Float2>() * parameters.size;

#pragma omp parallel for schedule(dynamic, 8)
        for (auto j = 0; j < static_cast<int>(grid.getRows()); ++j)
        {
            const auto first = static_cast<ASizeT>(j) * grid.getStride();
            for (auto i = first; i < first + grid.getColumns(); ++i)
            {
                const auto x = grid.getXs()[i];
                const auto z = grid.getZs()[i];
                auto at = Float4(x, Zero<Float>(), z, Zero<Float>()) * Float4(perFeature);
                if (parameters.warp != Zero<Float>())
                {
                    const auto place = at / Float4(WarpSize);
                    // (the noises' values, one along x and one along z)
                    const auto along = wwww(warpX.at(place, warpWidth));
                    const auto down = wwww(warpZ.at(place, warpWidth));
                    at += push * blend<false, true, false, true>(
                        blend<false, false, true, true>(along, down), Zero<Float4>()
                    );
                }
                auto value = Zero<Float>();
                if (ridges < One<Float>())
                {
                    value += (One<Float>() - ridges) * w(smooth.at(at, width));
                }
                if (ridges > Zero<Float>())
                {
                    value += ridges * w(ridged.at(at, width));
                }
                auto raised = parameters.height * max(Half<Float>() + value, Zero<Float>());
                if (parameters.edge > Zero<Float>())
                {
                    // in units of the slope's width, wider and narrower by the noise, but 0 at the edge itself
                    const auto reach =
                        max(One<Float>() + CoastShare * value, static_cast<Float>(0.1)) / parameters.edge;
                    const auto inside = max(half - abs(Float2(x, z)), Zero<Float2>()) * Float2(reach);
                    raised *= smoothStep(vectorization::x(inside)) * smoothStep(vectorization::y(inside));
                }
                grid.getHeights()[i] = raised;
            }
        }
        return grid;
    }
}
