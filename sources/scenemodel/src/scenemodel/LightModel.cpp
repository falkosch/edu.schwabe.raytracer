#include "scenemodel/LightModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const LightModel& a, const LightModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [name, description, type, angularRadius, emittingFaces, roll, position, direction, anchor,
                         color, brightness, gel, radius, length, twoSided, showsDisc, size, rotation, target, spot,
                         form, scale, profile, opening, texture, honeycomb, falloff, efficacy,
                         temperature] = a;
            const auto& [otherName, otherDescription, otherType, otherAngularRadius, otherEmittingFaces, otherRoll,
                         otherPosition, otherDirection, otherAnchor, otherColor, otherBrightness, otherGel, otherRadius,
                         otherLength, otherTwoSided, otherShowsDisc, otherSize, otherRotation, otherTarget,
                         otherSpot, otherForm, otherScale, otherProfile, otherOpening, otherTexture,
                         otherHoneycomb, otherFalloff, otherEfficacy, otherTemperature] = b;
            const auto sameAnchor = anchor.has_value() == otherAnchor.has_value()
                && (!anchor || allTrue(*anchor == *otherAnchor));
            return name == otherName && description == otherDescription && type == otherType
                && allTrue(position == otherPosition) && allTrue(direction == otherDirection)
                && angularRadius == otherAngularRadius && sameAnchor && color == otherColor
                && brightness == otherBrightness && gel == otherGel
                && radius == otherRadius && length == otherLength && twoSided == otherTwoSided
                && showsDisc == otherShowsDisc
                && allTrue(size == otherSize) && allTrue(rotation == otherRotation)
                && emittingFaces == otherEmittingFaces && allTrue(target == otherTarget) && roll == otherRoll
                && spot == otherSpot && form == otherForm && allTrue(scale == otherScale) && profile == otherProfile
                && opening == otherOpening && texture == otherTexture && honeycomb == otherHoneycomb
                && falloff == otherFalloff && efficacy == otherEfficacy && temperature == otherTemperature;
        }
    }

    bool LightModel::operator==(const LightModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
