#include "scenemodel/PhotometricOpeningModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const PhotometricOpeningModel& a, const PhotometricOpeningModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [kind, scale, size, height, glow] = a;
            const auto& [otherKind, otherScale, otherSize, otherHeight, otherGlow] = b;
            return kind == otherKind && scale == otherScale && allTrue(size == otherSize) && height == otherHeight
                && glow == otherGlow;
        }
    }

    bool PhotometricOpeningModel::operator==(const PhotometricOpeningModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
