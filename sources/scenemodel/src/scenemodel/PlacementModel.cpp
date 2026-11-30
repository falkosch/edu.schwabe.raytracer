#include "scenemodel/PlacementModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        bool sameMembers(const PlacementModel& a, const PlacementModel& b)
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [scale, rotation, translation, anchor] = a;
            const auto& [otherScale, otherRotation, otherTranslation, otherAnchor] = b;
            return allTrue3(scale == otherScale) && allTrue3(rotation == otherRotation)
                && allTrue3(translation == otherTranslation) && anchor == otherAnchor;
        }
    }

    bool PlacementModel::operator==(const PlacementModel& other) const
    {
        return sameMembers(*this, other);
    }
}
