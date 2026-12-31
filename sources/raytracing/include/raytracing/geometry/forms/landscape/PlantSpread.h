#pragma once

#include <vectorization.h>

#include <limits>

namespace raytracer
{
    using namespace vectorization;

    // How a kind of plant spreads over a landscape (placePlants), in the landscape's space
    struct PlantSpread
    {
        UInt_32 seed{1};
        // How many there are per unit of area, seen from above, before the limits below take some away
        Float density{};
        // How far its foot keeps from those of the plants that stand there already: its own kind's, and of the kinds
        // before it
        Float spacing{};
        // Its size, from the least to the most
        Float leastSize{One<Float>()};
        Float mostSize{One<Float>()};
        // Between which heights of the ground it grows
        Float lowest{-std::numeric_limits<Float>::infinity()};
        Float highest{std::numeric_limits<Float>::infinity()};
        // And between which slopes, in degrees: 0 is level
        Float flattest{};
        Float steepest{static_cast<Float>(90)};
        // How far one of the size 1 reaches around its foot: so far it keeps from the clearings
        Float crownRadius{};
        // How many different ones there are
        UInt_32 variants{1};

        [[nodiscard]] bool operator==(const PlantSpread&) const = default;
    };
}
