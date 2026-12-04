#include "scenemodel/PlacementModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const PlacementModel& a, const PlacementModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [scale, rotation, translation, anchor] = a;
            const auto& [otherScale, otherRotation, otherTranslation, otherAnchor] = b;
            return allTrue(scale == otherScale) && allTrue(rotation == otherRotation)
                && allTrue(translation == otherTranslation) && anchor == otherAnchor;
        }
    }

    bool PlacementModel::operator==(const PlacementModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
