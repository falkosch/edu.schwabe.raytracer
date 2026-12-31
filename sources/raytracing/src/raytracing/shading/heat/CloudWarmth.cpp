#include "raytracing/shading/heat/CloudWarmth.h"
#include "../../../stdafx.h"

#include "raytracing/shading/sky/clouds/hemisphere_square.h"

#include <cassert>
#include <utility>

namespace raytracer
{
    using sky::CloudCover;

    CloudWarmth::CloudWarmth(std::shared_ptr<const sky::Clouds> cloudsIn) : clouds(std::move(cloudsIn))
    {
        assert(clouds);
    }

    void CloudWarmth::prepare() const
    {
        std::call_once(prepared, [this]
        {
            texels.resize(Resolution * Resolution);
            constexpr auto Side = static_cast<int>(Resolution);
            constexpr auto Step = static_cast<Float>(2.0 / static_cast<double>(Side));
#pragma omp parallel for schedule(dynamic, 1)
            for (auto row = 0; row < Side; ++row)
            {
                for (auto column = 0; column < Side; ++column)
                {
                    const auto placeOf = [](const int texel)
                    {
                        return (static_cast<Float>(texel) + Half<Float>()) * Step - One<Float>();
                    };
                    const auto way = sky::hemisphereWay(placeOf(column), placeOf(row));
                    const auto length = length3(way);
                    const auto solidAngle = Half<Float>() * Step * Step / (length * length * length);
                    const auto seen =
                        clouds->cover(way / Float4(length), vectorization::sqrt(solidAngle));
                    texels[static_cast<ASizeT>(row) * Resolution + static_cast<ASizeT>(column)] =
                        {seen.share, seen.share * seen.height};
                }
            }
        });
    }

    CloudCover CloudWarmth::cover(const sky::AirPath& path, const Float spread, const bool gathers) const noexcept
    {
        if (!gathers)
        {
            return clouds->cover(path, spread);
        }
        assert(!texels.empty());
        const auto along = clamp(
            multiplyAdd(
                sky::hemispherePlace(path.direction()), Float4(static_cast<Float>(Resolution / 2)),
                Float4(static_cast<Float>(Resolution / 2) - Half<Float>())
            ),
            Zero<Float4>(), Float4(static_cast<Float>(Resolution) - static_cast<Float>(1.001))
        );
        const auto first = floor(along);
        const auto between = along - first;
        const auto* const corner =
            texels.data() + static_cast<ASizeT>(y(first)) * Resolution + static_cast<ASizeT>(x(first));
        // (the share and the height of both texels of a row, one after the other)
        const auto rowAt = [&](const CloudCover* const texel)
        {
            const auto before = Float2(texel[0].share, texel[0].height);
            const auto after = Float2(texel[1].share, texel[1].height);
            return before + (after - before) * Float2(x(between));
        };
        const auto nearer = rowAt(corner);
        const auto mixed = nearer + (rowAt(corner + Resolution) - nearer) * Float2(y(between));
        const auto share = x(mixed);
        return {share, share > Zero<Float>() ? y(mixed) / share : Zero<Float>()};
    }
}
