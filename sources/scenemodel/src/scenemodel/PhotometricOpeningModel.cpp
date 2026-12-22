#include "scenemodel/PhotometricOpeningModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const PhotometricOpeningModel& a, const PhotometricOpeningModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [kind, scale, size] = a;
            const auto& [otherKind, otherScale, otherSize] = b;
            return kind == otherKind && scale == otherScale && allTrue(size == otherSize);
        }
    }

    bool PhotometricOpeningModel::operator==(const PhotometricOpeningModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
