#include "scenemodel/SpotModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        bool sameMembers(const SpotModel& a, const SpotModel& b)
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [emitter, shutter, length, filter, cutoffAngle, gel, gobo, reflector, focus, barnDoors, tilt,
                         housing] = a;
            const auto& [otherEmitter, otherShutter, otherLength, otherFilter, otherCutoffAngle, otherGel, otherGobo,
                         otherReflector, otherFocus, otherBarnDoors, otherTilt, otherHousing] = b;
            return emitter == otherEmitter && shutter == otherShutter && length == otherLength
                && filter == otherFilter && cutoffAngle == otherCutoffAngle && gel == otherGel && gobo == otherGobo
                && reflector == otherReflector && focus == otherFocus && barnDoors == otherBarnDoors
                && allTrue(tilt == otherTilt) && housing == otherHousing;
        }
    }

    bool SpotModel::operator==(const SpotModel& other) const
    {
        return sameMembers(*this, other);
    }
}
