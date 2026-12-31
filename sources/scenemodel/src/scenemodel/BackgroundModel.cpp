#include "scenemodel/BackgroundModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const BackgroundModel& a, const BackgroundModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [kind, texture, projection, horizonRadius, rotation, brightness, color, environmentLight,
                latitude, day, time, axialTilt, north, turbidity, ground, air, sun, suns, bodies, stars, airglow,
                clouds, portals] = a;
            const auto& [otherKind, otherTexture, otherProjection, otherHorizonRadius, otherRotation, otherBrightness,
                otherColor, otherEnvironmentLight, otherLatitude, otherDay, otherTime, otherAxialTilt, otherNorth,
                otherTurbidity, otherGround, otherAir, otherSun, otherSuns, otherBodies, otherStars, otherAirglow,
                otherClouds, otherPortals] = b;
            return kind == otherKind && texture == otherTexture && projection == otherProjection
                && horizonRadius == otherHorizonRadius && allTrue(rotation == otherRotation)
                && brightness == otherBrightness && color == otherColor
                && environmentLight == otherEnvironmentLight && latitude == otherLatitude
                && day == otherDay && time == otherTime && axialTilt == otherAxialTilt && north == otherNorth
                && turbidity == otherTurbidity && ground == otherGround && air == otherAir && sun == otherSun
                && suns == otherSuns && bodies == otherBodies && stars == otherStars
                && airglow == otherAirglow && clouds == otherClouds && portals == otherPortals;
        }
    }

    bool BackgroundModel::hasAir() const noexcept
    {
        return kind == BackgroundKind::Sky && air;
    }

    bool BackgroundModel::isEnvironmentLight() const noexcept
    {
        return kind == BackgroundKind::Environment || hasAir() || environmentLight;
    }

    bool BackgroundModel::operator==(const BackgroundModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
