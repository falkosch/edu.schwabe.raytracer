#pragma once

#include "Anchor.h"

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // Placement of an object, applied in this order: scale, rotation in degrees about x, y and z, translation (of the
    // anchor)
    struct PlacementModel
    {
        Float3 scale{One<Float3>()};
        Float3 rotation{};
        Float3 translation{};
        Anchor anchor{Anchor::Center};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const PlacementModel& other) const noexcept;
    };
}
