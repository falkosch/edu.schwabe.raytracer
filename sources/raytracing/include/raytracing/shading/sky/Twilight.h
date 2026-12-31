#pragma once

#include "HosekWilkieSky.h"

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // The sky of a sun below the horizon, per that of the sun at the horizon, where Hosek and Wilkie's model ends: how
    // much of its light is left in each direction and band. The zenith has the brightness measured on Paranal (Patat,
    // Ugolnikov and Postylyakov 2006, UBVRI, from 5 to 15 degrees below the horizon, less the night sky's own, brought
    // to sea level) and falls between the horizon and 5 degrees as single scattering does. Over the sky it is
    // distributed by what the sun still scatters there: single scattering in a round atmosphere of molecules, haze and
    // ozone, half of it in the Earth's shadow, which rises opposite the sun, and light that scatters again. The ozone,
    // which takes the red on the sun's long way through the air, makes the zenith blue
    class Twilight
    {
    public:
        using BandBlocks = HosekWilkieSky::BandBlocks;

        // depression: the sun's below the horizon (radians, 0 or more; from Deepest on the same); horizon: the sky of
        // the sun at the horizon
        Twilight(Float depression, const HosekWilkieSky& horizon);

        // The factor of the horizon's radiance per band towards a unit direction above the horizon, in the sky's frame
        [[nodiscard]] BandBlocks above(const Float4& direction) const noexcept;

        // The factor of the horizontal irradiance, and so of the ground's light
        [[nodiscard]] const BandBlocks& ofGround() const noexcept;

        [[nodiscard]] Float depression() const noexcept;

        // Where the sky is far darker than the night's own light (radians: 30 degrees)
        static const Float Deepest;

    private:
        // Over the square roots of the direction's height and of half its angle to the sun about the vertical (its
        // sine), which are fine at the horizon and near the sun
        static constexpr ASizeT Rows = 24;
        static constexpr ASizeT Columns = 17;
        std::vector<BandBlocks, AlignedAllocator<BandBlocks>> factors;
        BandBlocks groundFactors;
        Float sunDepression;
    };
}
