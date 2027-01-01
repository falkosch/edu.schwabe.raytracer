#pragma once

#include "HeatPlume.h"
#include "PlumeAir.h"

#include <vectorization.h>

#include <span>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The warm air that rises from what is warmer than the air, in still air: above each source a plume, which widens
    // with the height as it draws in the air around it (Morton, Taylor and Turner 1956). By Heskestad's fits (1984; SFPE
    // Handbook, "Fire Plumes, Flame Height, and Air Entrainment"), which hold above weak sources as above fires: on the
    // axis the air is warmer by 9.1 (T / (g cp^2 rho^2))^(1/3) Q^(2/3) z^(-5/3) kelvins and rises at
    // 3.4 (g / (cp rho T))^(1/3) Q^(1/3) z^(-1/3) m/s, for the watts Q that the source gives to the air and the height
    // z above a virtual origin; to the sides both fall off as a normal distribution, to their half at
    // 0.12 sqrt(T0 / T) z. The origin lies 0.083 (Q / kW)^(2/5) metres above a point, and below a source of the
    // diameter D by the 2.1 D at which the plume is as wide as the source at its top (a fire's 1.02 D are those of a
    // plume that necks in above the flames). Nowhere warmer than the source. 40 W of a candle: 10 kelvins and 0.45 m/s
    // half a metre above it; 500 W of a heater a metre wide: 5 kelvins at its top.
    // What stands in a plume has warmer and faster air around it (SurfaceBalance): the ceiling above a lamp, the wall
    // above a heater, a hand above a candle. The air itself shows nothing: it is clear to a thermal camera
    class HeatPlumes
    {
    public:
        // The air's temperature (kelvins) and how many of the scene's units a metre has. Plumes without power count
        // for nothing
        HeatPlumes(std::span<const HeatPlume> plumes, Float air, Float unitsPerMeter);

        // How many plumes there are, and blocks of 8 of them
        [[nodiscard]] ASizeT size() const noexcept;
        [[nodiscard]] ASizeT blockCount() const noexcept;

        // The air of the block's plumes at the point (lane i: plume 8 block + i)
        [[nodiscard]] PlumeAir at(ASizeT block, const Float4& point) const noexcept;

        // HeatPlume::source of a plume
        [[nodiscard]] const Float4& source(ASizeT plume) const noexcept;

        // The excess below which a plume's air counts as the rest's (kelvins)
        static constexpr auto LeastExcess = static_cast<Float>(0.02);

    private:
        // 8 plumes: their axes (x, z), virtual origins and tops (y), in the scene's units; the excess and the speed
        // on the axis a metre above the origin, the most excess, and how far from the axis a plume has anything,
        // per height above the origin
        struct Block
        {
            Float8 x{Zero<Float8>()};
            Float8 z{Zero<Float8>()};
            Float8 origin{Zero<Float8>()};
            Float8 top{std::numeric_limits<Float>::infinity()};
            Float8 warmth{Zero<Float8>()};
            Float8 speed{Zero<Float8>()};
            Float8 most{Zero<Float8>()};
            Float8 reach{Zero<Float8>()};
        };

        std::vector<Block, AlignedAllocator<Block>> blocks;
        std::vector<Float4, AlignedAllocator<Float4>> sources;
        Float metersPerUnit;
        // the least height above an origin, where the fits end, in the scene's units
        Float leastHeight;
        Float reciprocalAir;
    };
}
