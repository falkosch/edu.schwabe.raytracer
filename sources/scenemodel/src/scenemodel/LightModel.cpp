#include "scenemodel/LightModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        bool sameMembers(const LightModel& a, const LightModel& b)
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [name, description, type, position, direction, angularRadius, anchor, color, brightness, radius,
                         length, twoSided, size, rotation, emittingFaces, target, roll, spot, form, scale, profile] = a;
            const auto& [otherName, otherDescription, otherType, otherPosition, otherDirection, otherAngularRadius,
                         otherAnchor, otherColor, otherBrightness, otherRadius, otherLength, otherTwoSided, otherSize,
                         otherRotation, otherEmittingFaces, otherTarget, otherRoll, otherSpot, otherForm, otherScale,
                         otherProfile] = b;
            const auto sameAnchor = anchor.has_value() == otherAnchor.has_value()
                && (!anchor || allTrue3(*anchor == *otherAnchor));
            return name == otherName && description == otherDescription && type == otherType
                && allTrue3(position == otherPosition) && allTrue3(direction == otherDirection)
                && angularRadius == otherAngularRadius && sameAnchor && color == otherColor
                && brightness == otherBrightness
                && radius == otherRadius && length == otherLength && twoSided == otherTwoSided
                && allTrue3(size == otherSize) && allTrue3(rotation == otherRotation)
                && emittingFaces == otherEmittingFaces && allTrue3(target == otherTarget) && roll == otherRoll
                && spot == otherSpot && form == otherForm && allTrue3(scale == otherScale) && profile == otherProfile;
        }
    }

    bool LightModel::operator==(const LightModel& other) const
    {
        return sameMembers(*this, other);
    }
}
