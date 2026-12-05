#include "scenemodel/SpotModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const SpotModel& a, const SpotModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [emitter, shutter, length, housing, filter, cutoffAngle, gobo, focus, gel, barnDoors, tilt,
                         reflector] = a;
            const auto& [otherEmitter, otherShutter, otherLength, otherHousing, otherFilter, otherCutoffAngle,
                         otherGobo, otherFocus, otherGel, otherBarnDoors, otherTilt, otherReflector] = b;
            return emitter == otherEmitter && shutter == otherShutter && length == otherLength
                && filter == otherFilter && cutoffAngle == otherCutoffAngle && gel == otherGel && gobo == otherGobo
                && reflector == otherReflector && focus == otherFocus && barnDoors == otherBarnDoors
                && allTrue(tilt == otherTilt) && housing == otherHousing;
        }
    }

    bool SpotModel::operator==(const SpotModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
