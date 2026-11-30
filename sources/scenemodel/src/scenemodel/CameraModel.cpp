#include "scenemodel/CameraModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        bool sameMembers(const CameraModel& a, const CameraModel& b)
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [position, lookAt, fieldOfView] = a;
            const auto& [otherPosition, otherLookAt, otherFieldOfView] = b;
            return allTrue3(position == otherPosition) && allTrue3(lookAt == otherLookAt)
                && fieldOfView == otherFieldOfView;
        }
    }

    bool CameraModel::operator==(const CameraModel& other) const
    {
        return sameMembers(*this, other);
    }
}
