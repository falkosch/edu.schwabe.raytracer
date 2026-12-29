#include "scenemodel/FogModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const FogModel& a, const FogModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [name, distance, color, dropletSize, anisotropy, shape, position, rotation, size, softness,
                form, scale, falloffHeight, baseHeight, wisps, wispSize, wispSeed] = a;
            const auto& [otherName, otherDistance, otherColor, otherDropletSize, otherAnisotropy, otherShape,
                otherPosition, otherRotation, otherSize, otherSoftness, otherForm, otherScale, otherFalloffHeight,
                otherBaseHeight, otherWisps, otherWispSize, otherWispSeed] = b;
            return name == otherName && distance == otherDistance && color == otherColor
                && dropletSize == otherDropletSize
                && anisotropy == otherAnisotropy && shape == otherShape && allTrue(position == otherPosition)
                && allTrue(rotation == otherRotation) && allTrue(size == otherSize) && softness == otherSoftness
                && form == otherForm && allTrue(scale == otherScale)
                && falloffHeight == otherFalloffHeight && baseHeight == otherBaseHeight && wisps == otherWisps
                && wispSize == otherWispSize && wispSeed == otherWispSeed;
        }
    }

    bool FogModel::operator==(const FogModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
