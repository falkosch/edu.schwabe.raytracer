#include "scenemodel/PortalModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const PortalModel& a, const PortalModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [name, position, rotation, size] = a;
            const auto& [otherName, otherPosition, otherRotation, otherSize] = b;
            return name == otherName && allTrue(position == otherPosition) && allTrue(rotation == otherRotation)
                && allTrue(size == otherSize);
        }
    }

    bool PortalModel::operator==(const PortalModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
