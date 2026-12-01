#include "scenemodel/LightModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        bool sameMembers(const LightModel& a, const LightModel& b)
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [name, description, type, position, direction, angularRadius, color, brightness, radius, size,
                         rotation, emittingFaces, target, roll, spot] = a;
            const auto& [otherName, otherDescription, otherType, otherPosition, otherDirection, otherAngularRadius,
                         otherColor, otherBrightness, otherRadius, otherSize, otherRotation, otherEmittingFaces,
                         otherTarget, otherRoll, otherSpot] = b;
            return name == otherName && description == otherDescription && type == otherType
                && allTrue3(position == otherPosition) && allTrue3(direction == otherDirection)
                && angularRadius == otherAngularRadius && color == otherColor && brightness == otherBrightness
                && radius == otherRadius && allTrue3(size == otherSize) && allTrue3(rotation == otherRotation)
                && emittingFaces == otherEmittingFaces && allTrue3(target == otherTarget) && roll == otherRoll
                && spot == otherSpot;
        }
    }

    bool LightModel::operator==(const LightModel& other) const
    {
        return sameMembers(*this, other);
    }
}
