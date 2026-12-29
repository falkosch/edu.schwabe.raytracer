#pragma once

#include "raytracing/shading/spectral/spectrum.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A sky's light at one time of the day, at a context's wavelengths: what warmed a surface then (SkyCourse). The sky
    // varies linearly with the direction, so that a surface that faces up takes up what it does of the sky itself, and
    // upright ones do on average and by how much more those facing the sun get than those facing away from it (each
    // within a tenth), without the noise of its glow around the sun; the ground below the horizon is even
    struct Daylight
    {
        // The unit direction towards the sun and its irradiance on a surface facing it (0 below the horizon)
        Float4 sunDirection{Zero<Float4>()};
        spectral::Spectrum sun{spectral::Spectrum::zero()};

        // The sky's radiance: this and per component of the direction; and the ground's
        spectral::Spectrum sky{spectral::Spectrum::zero()};
        spectral::Spectrum skyX{spectral::Spectrum::zero()};
        spectral::Spectrum skyY{spectral::Spectrum::zero()};
        spectral::Spectrum skyZ{spectral::Spectrum::zero()};
        spectral::Spectrum ground{spectral::Spectrum::zero()};

        // The radiance that a ray in the unit direction finds beyond the scene, without the sun
        [[nodiscard]] spectral::Spectrum radiance(const Float4& direction) const noexcept;

        // The light between this one's time and the other's, by the share of the way
        [[nodiscard]] Daylight towards(const Daylight& other, Float share) const noexcept;
    };
}
