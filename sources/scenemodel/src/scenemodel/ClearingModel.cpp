#include "scenemodel/ClearingModel.h"
#include "../stdafx.h"

#include "scenemodel/FormModel.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const ClearingModel& a, const ClearingModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [shape, position, size, rotation, radius, points, objects, margin, blend, height] = a;
            const auto& [otherShape, otherPosition, otherSize, otherRotation, otherRadius, otherPoints, otherObjects,
                         otherMargin, otherBlend, otherHeight] = b;
            return shape == otherShape && allTrue(position == otherPosition) && allTrue(size == otherSize)
                && rotation == otherRotation && radius == otherRadius && sameProfile(points, otherPoints)
                && objects == otherObjects && margin == otherMargin && blend == otherBlend && height == otherHeight;
        }
    }

    bool ClearingModel::operator==(const ClearingModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
