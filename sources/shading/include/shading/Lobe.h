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
    // densities (multiple importance sampling). A light's highlight is its irradiance from its directions times
    // value(), with the Fresnel reflectance at fresnelCosines().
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

        // The lobe's value alone, without the cosine, for the directions the light comes from: what a light's
        // irradiance from a direction is weighed by for its highlight. spread is the sine of the angular radius of
        // the light's source around the directions (0: a point, a shadow ray's direction): a lobe may widen by it,
        // for a light with a size that one direction stands for (Karis 2013's representative point), or ignore it
        [[nodiscard]] virtual Float8 value(const Float3x8& directions, Float spread) const noexcept = 0;

        // The factor on the lobe widened by the spread that keeps its energy for a source of that size (Karis 2013);
        // 1 without a spread and for a lobe that doesn't widen
        [[nodiscard]] virtual Float spreadNormalization(Float spread) const noexcept = 0;

        // The cosines the Fresnel reflectance takes for light from the directions (LobeSamples::fresnelCosines)
        [[nodiscard]] virtual Float8 fresnelCosines(const Float3x8& directions) const noexcept = 0;

        // 8 directions for 8 points of the unit square, one per lane
        virtual LobeSamples sample(const Float8& xiX, const Float8& xiY) const noexcept = 0;
    };
}
