#include "scenemodel/SolidNoiseModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const SolidNoiseModel& a, const SolidNoiseModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [size, shape, octaves, detail, seed] = a;
            const auto& [otherSize, otherShape, otherOctaves, otherDetail, otherSeed] = b;
            return allTrue(size == otherSize) && shape == otherShape && octaves == otherOctaves
                && detail == otherDetail && seed == otherSeed;
        }
    }

    bool SolidNoiseModel::operator==(const SolidNoiseModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
