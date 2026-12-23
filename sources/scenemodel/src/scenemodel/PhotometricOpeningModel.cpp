#include "scenemodel/PhotometricOpeningModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const PhotometricOpeningModel& a, const PhotometricOpeningModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [kind, scale, size, height] = a;
            const auto& [otherKind, otherScale, otherSize, otherHeight] = b;
            return kind == otherKind && scale == otherScale && allTrue(size == otherSize) && height == otherHeight;
        }
    }

    bool PhotometricOpeningModel::operator==(const PhotometricOpeningModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
