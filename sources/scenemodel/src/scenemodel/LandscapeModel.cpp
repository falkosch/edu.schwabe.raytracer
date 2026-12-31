#include "scenemodel/LandscapeModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const LandscapeModel& a, const LandscapeModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [seed, size, height, featureSize, roughness, ridges, warp, edge, erosion, steepest, depth,
                         resolution, clearings, cuts] = a;
            const auto& [otherSeed, otherSize, otherHeight, otherFeatureSize, otherRoughness, otherRidges, otherWarp,
                         otherEdge, otherErosion, otherSteepest, otherDepth, otherResolution, otherClearings,
                         otherCuts] = b;
            return seed == otherSeed && allTrue(size == otherSize) && height == otherHeight
                && featureSize == otherFeatureSize && roughness == otherRoughness && ridges == otherRidges
                && warp == otherWarp && edge == otherEdge && erosion == otherErosion && steepest == otherSteepest
                && depth == otherDepth && resolution == otherResolution && clearings == otherClearings
                && cuts == otherCuts;
        }
    }

    bool LandscapeModel::operator==(const LandscapeModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
