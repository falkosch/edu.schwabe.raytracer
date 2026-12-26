#pragma once

#include <vectorization.h>

#include <span>

namespace raytracer
{
    using namespace vectorization;

    // Up to 8 points that stand for the surface of a light whose light doesn't come from about its middle (a sign of
    // bent tubes, a ring, a long tube): the samples of the fog along a ray are placed by them (FogRow). They are rough:
    // what a sample brings is the light's own.
    struct LightParts
    {
        // The points relative to the light's position, each one's share of the light (their sum is 1, 0 for a lane
        // without a part), and the mean squared distance of the surface around it, which adds to the squared distance
        // that its light falls off by
        Float3x8 centers;
        Float8 shares;
        Float8 sizesSquared;
        ASizeT count{};

        // None
        LightParts() noexcept = default;

        // The parts of a surface given by points with their areas, grouped around the parts that they are nearest to
        [[nodiscard]] static LightParts of(std::span<const Float4> points, std::span<const Float> areas);

        // Those of a long shape of the half sizes along its three axes: along the longest of these, or none where that
        // isn't long for the others
        [[nodiscard]] static LightParts along(const Float4& first, const Float4& second, const Float4& third) noexcept;
    };
}
