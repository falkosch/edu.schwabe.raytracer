#include "scenemodel/BackgroundModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const BackgroundModel& a, const BackgroundModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [kind, texture, projection, horizonRadius, rotation, brightness, color, latitude, day, time,
                axialTilt, north, turbidity, ground] = a;
            const auto& [otherKind, otherTexture, otherProjection, otherHorizonRadius, otherRotation, otherBrightness,
                otherColor, otherLatitude, otherDay, otherTime, otherAxialTilt, otherNorth, otherTurbidity,
                otherGround] = b;
            return kind == otherKind && texture == otherTexture && projection == otherProjection
                && horizonRadius == otherHorizonRadius && allTrue(rotation == otherRotation)
                && brightness == otherBrightness && color == otherColor && latitude == otherLatitude
                && day == otherDay && time == otherTime && axialTilt == otherAxialTilt && north == otherNorth
                && turbidity == otherTurbidity && ground == otherGround;
        }
    }

    bool BackgroundModel::operator==(const BackgroundModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
