#include "raytracing/shading/sky/clouds/CloudMap.h"
#include "../../../../stdafx.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace raytracer::sky
{
    namespace
    {
        // Rays per side of a texel
        constexpr auto Rays = 2;

        // The way to a place of the square, both sides from -1 to 1: its direction times its length
        [[nodiscard]] Float4 wayTo(const Float u, const Float v) noexcept
        {
            const auto alongX = Half<Float>() * (u + v);
            const auto alongZ = Half<Float>() * (u - v);
            return Float4(
                alongX, One<Float>() - vectorization::abs(alongX) - vectorization::abs(alongZ), alongZ, Zero<Float>()
            );
        }
    }

    CloudMap::CloudMap(const Clouds& clouds, const std::function<BandBlocks(const Float4&)>& clearSky)
        : texels(Resolution * Resolution)
    {
        constexpr auto Side = static_cast<int>(Resolution);
        constexpr auto Step = static_cast<Float>(2.0 / static_cast<double>(Side * Rays));
        std::array<BandBlocks, Resolution> sums;
        std::array<BandBlocks, Resolution> irradiances;
        std::array<Float, Resolution> solidAngles{};
#pragma omp parallel for schedule(dynamic, 1)
        for (auto row = 0; row < Side; ++row)
        {
            BandBlocks sumOfRow{Zero<Float8>(), Zero<Float8>()};
            auto irradianceOfRow = sumOfRow;
            auto solidAngleOfRow = Zero<Float>();
            for (auto column = 0; column < Side; ++column)
            {
                BandBlocks light{Zero<Float8>(), Zero<Float8>()};
                auto ofClouds = Zero<Float>();
                auto passed = Zero<Float>();
                for (auto ray = 0; ray < Rays * Rays; ++ray)
                {
                    const auto placeOf = [](const int texel, const int part)
                    {
                        return (static_cast<Float>(texel * Rays + part) + Half<Float>()) * Step - One<Float>();
                    };
                    const auto way = wayTo(placeOf(column, ray % Rays), placeOf(row, ray / Rays));
                    const auto length = length3(way);
                    const auto direction = way / Float4(length);
                    // (the square's part of the octahedron, as far away and as slanted as it is)
                    const auto solidAngle = Half<Float>() * Step * Step / (length * length * length);
                    const auto view = clouds.view(direction, vectorization::sqrt(solidAngle));
                    const auto clear = clearSky(direction);
                    const auto sum = BandBlocks{
                        multiplyAdd(clear[0], view.ofSky[0], view.light[0]),
                        multiplyAdd(clear[1], view.ofSky[1], view.light[1])
                    };
                    const auto luminance = HosekWilkieSky::luminanceOf(sum);
                    ofClouds +=
                        luminance > Zero<Float>() ? HosekWilkieSky::luminanceOf(view.light) / luminance : Zero<Float>();
                    passed += view.transmittance;
                    solidAngleOfRow += solidAngle;
                    for (auto block = Zero<ASizeT>(); block < light.size(); ++block)
                    {
                        light[block] += sum[block];
                        sumOfRow[block] += sum[block] * Float8(solidAngle);
                        irradianceOfRow[block] += sum[block] * Float8(solidAngle * y(direction));
                    }
                }
                constexpr auto PerRay = static_cast<Float>(1.0 / (Rays * Rays));
                light[0] *= Float8(PerRay);
                light[1] *= Float8(PerRay);
                light[1] = Float8(
                    lowerHalf(light[1]),
                    blend<false, false, true, true>(
                        upperHalf(light[1]), Float4(Zero<Float>(), Zero<Float>(), ofClouds * PerRay, passed * PerRay)
                    )
                );
                texels[static_cast<ASizeT>(row) * Resolution + static_cast<ASizeT>(column)] = light;
            }
            sums[static_cast<ASizeT>(row)] = sumOfRow;
            irradiances[static_cast<ASizeT>(row)] = irradianceOfRow;
            solidAngles[static_cast<ASizeT>(row)] = solidAngleOfRow;
        }
        auto solidAngle = Zero<Float>();
        for (auto row = Zero<ASizeT>(); row < Resolution; ++row)
        {
            solidAngle += solidAngles[row];
            for (auto block = Zero<ASizeT>(); block < whole.size(); ++block)
            {
                whole[block] += sums[row][block];
                facingUp[block] += irradiances[row][block];
            }
        }
        // (the texels' solid angles sum up to the hemisphere's but for the rays' coarseness)
        const auto scale = Float8(Two<Float>() * Pi<Float>() / solidAngle);
        for (auto block = Zero<ASizeT>(); block < whole.size(); ++block)
        {
            whole[block] *= scale;
            facingUp[block] *= scale;
        }
    }

    CloudMap::Radiance CloudMap::at(const Float4& direction) const noexcept
    {
        const auto sizes = abs(direction);
        const auto way = direction
            * Float4(One<Float>() / (x(sizes) + max(y(direction), Zero<Float>()) + z(sizes)));
        const auto places = blend<false, true, false, false>(
            Float4(x(way) + z(way)), Float4(x(way) - z(way))
        );
        const auto along = clamp(
            multiplyAdd(places, Float4(static_cast<Float>(Resolution / 2)),
                Float4(static_cast<Float>(Resolution / 2) - Half<Float>())),
            Zero<Float4>(), Float4(static_cast<Float>(Resolution) - static_cast<Float>(1.001))
        );
        const auto first = floor(along);
        const auto between = along - first;
        const auto u = Float8(x(between));
        const auto v = Float8(y(between));
        const auto* const corner =
            texels.data() + static_cast<ASizeT>(y(first)) * Resolution + static_cast<ASizeT>(x(first));
        const auto at = [&](const ASizeT block)
        {
            const auto nearer = corner[0][block] + (corner[1][block] - corner[0][block]) * u;
            const auto farther = corner[Resolution][block]
                + (corner[Resolution + 1][block] - corner[Resolution][block]) * u;
            return nearer + (farther - nearer) * v;
        };
        Radiance radiance{{at(0), at(1)}, Zero<Float>(), Zero<Float>()};
        const auto shares = upperHalf(radiance.bands[1]);
        radiance.ofClouds = z(shares);
        radiance.transmittance = w(shares);
        return radiance;
    }

    const CloudMap::BandBlocks& CloudMap::sum() const noexcept
    {
        return whole;
    }

    const CloudMap::BandBlocks& CloudMap::irradiance() const noexcept
    {
        return facingUp;
    }
}
