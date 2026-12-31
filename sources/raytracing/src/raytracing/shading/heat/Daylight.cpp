#include "raytracing/shading/heat/Daylight.h"
#include "../../../stdafx.h"

namespace raytracer
{
    spectral::Spectrum Daylight::radiance(const Float4& direction) const noexcept
    {
        // (a branch: most rays of the open country end at either)
        if (y(direction) < Zero<Float>())
        {
            return ground;
        }
        using Lanes = spectral::SpectralVector;
        const auto along = skyX.data * Lanes(x(direction)) + skyY.data * Lanes(y(direction))
            + skyZ.data * Lanes(z(direction));
        return spectral::Spectrum{max(sky.data + along, Zero<Lanes>())};
    }

    DaylightSun Daylight::sun(const ASizeT index) const noexcept
    {
        const auto left = One<Float>() - way;
        const auto& before = suns[index];
        const auto& after = nextSuns[index];
        return {
            normalize3(before.direction * Float4(left) + after.direction * Float4(way)),
            before.irradiance * left + after.irradiance * way, before.passed * left + after.passed * way
        };
    }

    Float Daylight::passedTo(const Float4& point, const ASizeT index, const Float onAverage) const noexcept
    {
        if (!(remembered > Zero<Float>()) || index >= shades.size() || !shades[index])
        {
            return onAverage;
        }
        const auto& shade = *shades[index];
        if (allTrue(carried == Zero<Float4>()))
        {
            return onAverage + (shade.at(point) - onAverage) * remembered;
        }
        // (a sample stands for the times around its own: half of its age to either side, or a cloud that passed then
        // would be noise)
        constexpr auto Places = 8;
        auto sum = Zero<Float>();
        for (auto place = 0; place < Places; ++place)
        {
            constexpr auto PerPlace = static_cast<Float>(1.0 / Places);
            const auto age = Half<Float>() + (static_cast<Float>(place) + Half<Float>()) * PerPlace;
            sum += shade.at(point + carried * Float4(age)) * PerPlace;
        }
        return onAverage + (sum - onAverage) * remembered;
    }

    Daylight Daylight::towards(const Daylight& other, const Float share) const noexcept
    {
        const auto left = One<Float>() - share;
        return {
            sky * left + other.sky * share, skyX * left + other.skyX * share, skyY * left + other.skyY * share,
            skyZ * left + other.skyZ * share, ground * left + other.ground * share
        };
    }

    Daylight& Daylight::operator+=(const Daylight& other) noexcept
    {
        sky += other.sky;
        skyX += other.skyX;
        skyY += other.skyY;
        skyZ += other.skyZ;
        ground += other.ground;
        return *this;
    }
}
