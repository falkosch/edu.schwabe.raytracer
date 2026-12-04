#include "scenemodel/SpotOutlineModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const SpotOutlineModel& a, const SpotOutlineModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [shape, radius, size] = a;
            const auto& [otherShape, otherRadius, otherSize] = b;
            return shape == otherShape && radius == otherRadius && allTrue(size == otherSize);
        }
    }

    bool SpotOutlineModel::operator==(const SpotOutlineModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
