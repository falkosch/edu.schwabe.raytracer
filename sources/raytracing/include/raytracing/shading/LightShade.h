#pragma once

#include <vectorization.h>

#include <functional>
#include <limits>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // How much of a directional light reaches the scene's points, past what stands far before it: a sky's clouds. A
    // map across the light's beam, around the scene's origin, linear between its texels; beyond its edges it goes on
    // mirrored
    class LightShade
    {
    public:
        static constexpr ASizeT Resolution = 512;

        // The share of the light that passes to 8 points (called by several threads at once)
        using Passed = std::function<Float8(const Float3x8& points)>;

        // direction: the unit direction towards the light; texel: the map's texels' size, above 0; below: the height
        // up to which the map holds, that of the clouds' base: what lies higher asks each time
        LightShade(
            const Float4& direction, Float texel, Passed passed, Float below = std::numeric_limits<Float>::max()
        );

        // The share that reaches a point
        [[nodiscard]] Float at(const Float4& point) const noexcept;

        // The share on average
        [[nodiscard]] Float mean() const noexcept;

    private:
        // The beam's sides, per texel
        Float4 sideU;
        Float4 sideV;
        std::vector<Float, AlignedAllocator<Float, YMM_ALIGNMENT>> shares;
        Float average;
        Float mapped;
        Passed itself;
    };
}
