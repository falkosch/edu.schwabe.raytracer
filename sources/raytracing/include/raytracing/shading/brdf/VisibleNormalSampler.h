#pragma once

#include <vectorization.h>

namespace raytracer::brdf
{
    using namespace vectorization;

    // Samples the GGX distribution of the normals visible from the view direction V at a surface with the normal N
    // and the roughness alpha (Heitz 2018, sampleGGXNormal): what depends on the hit alone, computed once for all of
    // its samples, which come one by one or 8 at a time in SIMD lanes.
    struct VisibleNormalSampler
    {
        // the tangent frame around N as the rows of a matrix: frame * v takes v into it (dot products with the rows),
        // v * frame back out (the rows weighed by the components)
        MFloat4x4 frame;

        // the stretch of the tangent plane by alpha: (alpha, alpha, 1, 0)
        Float4 alphaStretch;

        // the frame around the stretched view direction Vh (its last row), in the tangent frame
        MFloat4x4 hemisphereFrame;

        VisibleNormalSampler(const Float4& N, const Float4& V, Float alpha) noexcept;

        // The microfacet normal for two uniform numbers xi (in xy)
        [[nodiscard]] Float4 sample(const Float4& xi) const noexcept;

        // The microfacet normals for the uniform numbers of 8 samples, one per lane: sample's steps lane-wise, apart
        // from it by rounding
        [[nodiscard]] Float3x8 sample(const Float8& xiX, const Float8& xiY) const noexcept;
    };
}
