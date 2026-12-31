#pragma once

#include "PlantModel.h"

#include <vectorization.h>

#include <optional>
#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // A kind of plant that grows on a landscape (raytracer::placePlants): how many, how far apart and where. Where each
    // one stands comes from the seed, on the ground and beside the landscape's clearings, its crown too. In the
    // landscape's space
    struct PlantsModel
    {
        // The largest seed (the smallest is 0) and the most variants
        static constexpr int MaxSeed = 1 << 30;
        static constexpr int MaxVariants = 1024;

        std::string name;
        PlantModel plant{};
        // Other places and sizes
        int seed{1};
        // A tree: how many different ones grow there, by the seeds from its own on (1 or more). Each takes the memory
        // of a mesh, whatever the number of plants
        int variants{3};
        // How many there are per unit of area, seen from above, before the limits below take some away
        Float density{static_cast<Float>(0.05)};
        // The least distance between its foot and those of its own kind and of the kinds before it in the list
        Float spacing{One<Float>()};
        // Its size, from the least to the most (above 0): a factor of the plant's own
        Float leastSize{static_cast<Float>(0.8)};
        Float mostSize{static_cast<Float>(1.2)};
        // Between which heights above the sea it grows; none: no limit
        std::optional<Float> lowest;
        std::optional<Float> highest;
        // Between which slopes of the ground, in degrees: 0 is level, 90 a wall
        Float flattest{};
        Float steepest{static_cast<Float>(45)};
        // A tree: the share of them that have died, each at another time within the years that it takes to rot (its
        // form's TreeConditionModel::yearsToRot). What a storm did to them is the landscape's, ObjectModel::storm:
        // their form's own has no part in it
        Float dead{};

        [[nodiscard]] bool operator==(const PlantsModel&) const = default;
    };
}
