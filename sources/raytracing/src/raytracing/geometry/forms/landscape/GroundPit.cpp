#include "raytracing/geometry/forms/landscape/GroundPit.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    bool GroundPit::operator==(const GroundPit& other) const noexcept
    {
        // stops compiling when a member is added
        const auto& [footA, radiusA, depthA, directionA, crumbledA, bareA] = *this;
        const auto& [footB, radiusB, depthB, directionB, crumbledB, bareB] = other;
        return allTrue(footA == footB) && radiusA == radiusB && depthA == depthB && directionA == directionB
            && crumbledA == crumbledB && bareA == bareB;
    }
}
