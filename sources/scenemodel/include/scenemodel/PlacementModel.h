#pragma once

#include "Anchor.h"
#include "Vector3.h"

namespace scenemodel
{
    // Placement of an object, applied in this order: scale, rotation in degrees about x, y and z, translation (of the
    // anchor)
    struct PlacementModel
    {
        Vector3 scale{1.f, 1.f, 1.f};
        Vector3 rotation{};
        Vector3 translation{};
        Anchor anchor{Anchor::Center};

        bool operator==(const PlacementModel&) const = default;
    };
}
