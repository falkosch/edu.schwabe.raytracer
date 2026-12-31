#include "raytracing/geometry/forms/landscape/LandscapeParameters.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    bool LandscapeParameters::operator==(const LandscapeParameters& other) const noexcept
    {
        // stops compiling when a member is added
        const auto& [seedA, sizeA, heightA, featureSizeA, roughnessA, ridgesA, warpA, edgeA, erosionA, steepestA,
                     depthA, resolutionA, coarsenessA, clearingsA, pitsA] = *this;
        const auto& [seedB, sizeB, heightB, featureSizeB, roughnessB, ridgesB, warpB, edgeB, erosionB, steepestB,
                     depthB, resolutionB, coarsenessB, clearingsB, pitsB] = other;
        return seedA == seedB && allTrue(sizeA == sizeB) && heightA == heightB && featureSizeA == featureSizeB
            && roughnessA == roughnessB && ridgesA == ridgesB && warpA == warpB && edgeA == edgeB
            && erosionA == erosionB && steepestA == steepestB && depthA == depthB && resolutionA == resolutionB
            && coarsenessA == coarsenessB && clearingsA == clearingsB && pitsA == pitsB;
    }
}
