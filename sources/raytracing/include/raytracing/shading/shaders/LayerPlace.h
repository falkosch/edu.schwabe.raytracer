#pragma once

#include "../../common/noise/OctaveNoise.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct FacetIntersection;

    // Where a layer of a surface lies (LayeredShader), in the scene: between two heights and two slopes, in patches
    // of noise. Everywhere by default.
    class LayerPlace final
    {
    public:
        LayerPlace() noexcept;

        // From the lowest to the highest height (y in the scene; infinite: no limit), each limit blending over a
        // range of that length, half of it to each side
        void setHeights(Float lowest, Float highest, Float blend) noexcept;

        // From the flattest to the steepest slope (the angle of the smoothed normal, with its bumps, to straight up, in
        // radians: 0 level ground, a right angle a wall, pi a ceiling; those two ends are no limits), each limit
        // blending over that angle, half of it to each side
        void setSlopes(Float flattest, Float steepest, Float blend) noexcept;

        // The share of the surface within these limits that it covers, 0 to 1, in patches of a size (lengths of the
        // scene; 0: none, an even mixture) whose edges blend by a softness from 0 (sharp) to 1. Where the limits
        // blend, the patches get smaller
        void setPatches(Float cover, Float size, Float softness, UInt_32 seed) noexcept;

        // Whether it has patches, which take the ray's width at the hit (FacetIntersection::width)
        [[nodiscard]] bool hasPatches() const noexcept;

        // How much of the surface it covers at the hit, 0 to 1
        [[nodiscard]] Float shareAt(const FacetIntersection& hit) const noexcept;

    private:
        // The four limits in the lanes: above the lowest and below the highest height, steeper than the flattest and
        // flatter than the steepest slope. The share is (value - edge) * steepness + offset there: no limit has the
        // steepness 0 and the offset 1
        Float4 edges;
        Float4 steepness;
        Float4 offsets;
        OctaveNoise noise;
        Float cover;
        // 1 / the patches' size, 0 for none
        Float perSize;
        Float softness;
    };
}
