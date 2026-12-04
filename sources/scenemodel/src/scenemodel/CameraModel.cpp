#include "scenemodel/CameraModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const CameraModel& a, const CameraModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [position, lookAt, fieldOfView] = a;
            const auto& [otherPosition, otherLookAt, otherFieldOfView] = b;
            return allTrue(position == otherPosition) && allTrue(lookAt == otherLookAt)
                && fieldOfView == otherFieldOfView;
        }
    }

    bool CameraModel::operator==(const CameraModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
