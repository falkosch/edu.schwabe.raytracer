#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // How a surface goes on around a point of it, to first order: what a ray's footprint there needs to filter textures
    // (RayCone). In the space of the form or of the scene, as the function that gives it says
    struct SurfaceDifferentials
    {
        // The gradients of the texture coordinates u and v (w 0): how much they grow per unit along each axis, for
        // steps along the surface
        Float4 uGradient;
        Float4 vGradient;

        // The mean curvature: how far the normal turns (radians) per unit along the surface, the mean over the
        // directions along it. Positive where the surface is convex seen from the side its normal points to, 0 where it
        // is flat
        Float curvature;

        // Flat, one texel all over
        SurfaceDifferentials() noexcept;

        SurfaceDifferentials(
            const Float4& uGradient, const Float4& vGradient, Float curvature = Zero<Float>()
        ) noexcept;

        // Those of the surface placed by a matrix, whose transposed inverse this takes, with the unit normal at the
        // point before it was placed. The curvature is exact where the matrix scales alike along each axis; elsewhere
        // it is that of the direction in which it scales the surface by its area's root
        [[nodiscard]] SurfaceDifferentials
        placed(const MFloat4x4& transposeInverseMatrix, const Float4& normal) const noexcept;
    };
}
