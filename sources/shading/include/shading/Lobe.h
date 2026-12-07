#pragma once

#include "shading/LobeSamples.h"

namespace shading
{
    using namespace vectorization;

    // A lobe of a BSDF, or a phase function, around a hit's normal and view direction: how much of the light from a
    // direction it scatters to the viewer, and directions sampled by that, 8 at a time in SIMD lanes. Without what
    // depends on the wavelength (the lobe's colour, its Fresnel reflectance): the raytracer weighs the lanes'
    // results by them. Light transport composes lobes by these three functions alone: a ray per sampled direction
    // weighed by LobeSamples::weights, a light's shadow ray by evaluate(), and both against each other by their
    // densities (multiple importance sampling).
    class Lobe
    {
    public:
        Lobe() noexcept = default;
        Lobe(const Lobe&) noexcept = default;
        Lobe(Lobe&&) noexcept = default;
        Lobe& operator=(const Lobe&) noexcept = default;
        Lobe& operator=(Lobe&&) noexcept = default;
        virtual ~Lobe() = default;

        // The lobe's value for the directions the light comes from, times the cosine to the normal (a phase function's
        // value as it is); 0 where it scatters nothing
        [[nodiscard]] virtual Float8 evaluate(const Float3x8& directions) const noexcept = 0;

        // The density per solid angle that sample() gives the directions with
        [[nodiscard]] virtual Float8 density(const Float3x8& directions) const noexcept = 0;

        // 8 directions for 8 points of the unit square, one per lane
        virtual LobeSamples sample(const Float8& xiX, const Float8& xiY) const noexcept = 0;
    };
}
