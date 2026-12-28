#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The tangents of a facet's corners, along which a normal map's x lies (computeTangents, or a file's own), as the
    // barycentric interpolation takes them: the first corner's and the other two's differences from it
    struct [[nodiscard]] FacetTangents
    {
        // The tangents in x, y and z, of length 1; in the first one's w the side of the bitangent, cross(normal,
        // tangent) times it: 1 or -1 (mirrored texture coordinates), 0 for a facet whose texture coordinates tell no
        // direction. The differences' w is 0
        Float4 first{};
        Float4 toSecond{};
        Float4 toThird{};

        FacetTangents() noexcept = default;

        FacetTangents(const Float4& v0, const Float4& v1, const Float4& v2, Float side) noexcept;

        // The tangent at the barycentric coordinates { u, v } (each the same in every lane), not normalized, the side
        // in w
        [[nodiscard]] Float4 at(const Float4& u, const Float4& v) const noexcept;
    };
}
