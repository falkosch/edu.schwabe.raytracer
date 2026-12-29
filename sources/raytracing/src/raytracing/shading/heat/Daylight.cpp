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

    Daylight Daylight::towards(const Daylight& other, const Float share) const noexcept
    {
        const auto left = One<Float>() - share;
        return {
            normalize3(sunDirection * Float4(left) + other.sunDirection * Float4(share)),
            sun * left + other.sun * share, sky * left + other.sky * share, skyX * left + other.skyX * share,
            skyY * left + other.skyY * share, skyZ * left + other.skyZ * share, ground * left + other.ground * share
        };
    }
}
