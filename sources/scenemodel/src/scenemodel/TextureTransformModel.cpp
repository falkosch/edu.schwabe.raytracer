#include "scenemodel/TextureTransformModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const TextureTransformModel& a, const TextureTransformModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [scale, rotation, translation] = a;
            const auto& [otherScale, otherRotation, otherTranslation] = b;
            return allTrue(scale == otherScale) && rotation == otherRotation
                && allTrue(translation == otherTranslation);
        }
    }

    bool TextureTransformModel::operator==(const TextureTransformModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
