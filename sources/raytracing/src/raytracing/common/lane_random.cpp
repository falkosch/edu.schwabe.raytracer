#include "raytracing/common/lane_random.h"
#include "../../stdafx.h"

#include <shading/sampling.h>

namespace raytracer
{
    Float8 laneRandom(const UInt8_32& seeds, const UInt_32 use) noexcept
    {
        // 24 bits: as many as a float holds
        return convert<Float8>(shading::deriveSeeds(seeds, UInt8_32(use)) >> 8u)
            * Float8(static_cast<Float>(1.0 / 16777216.0));
    }

    Float8 laneVariation(const UInt8_32& seeds, const UInt_32 use) noexcept
    {
        return Two<Float8>() * laneRandom(seeds, use) - One<Float8>();
    }
}
