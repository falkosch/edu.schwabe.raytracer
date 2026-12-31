#include "scenemodel/random_share.h"
#include "../stdafx.h"

#include <shading/sampling.h>

namespace scenemodel
{
    using namespace vectorization;

    Float randomShare(const UInt_32 seed, const UInt_32 use) noexcept
    {
        constexpr UInt_32 DroppedBits = 8;
        constexpr auto PerStep = static_cast<Float>(1.0 / 16777216.0);
        return static_cast<Float>(shading::deriveSeed(seed, use) >> DroppedBits) * PerStep;
    }
}
