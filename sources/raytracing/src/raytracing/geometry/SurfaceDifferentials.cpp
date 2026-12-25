#include "raytracing/geometry/SurfaceDifferentials.h"
#include "../../stdafx.h"

namespace raytracer
{
    SurfaceDifferentials::SurfaceDifferentials() noexcept
        : uGradient(Zero<Float4>()), vGradient(Zero<Float4>()), curvature()
    {
    }

    SurfaceDifferentials::SurfaceDifferentials(
        const Float4& uGradientIn, const Float4& vGradientIn, const Float curvatureIn
    ) noexcept
        : uGradient(uGradientIn), vGradient(vGradientIn), curvature(curvatureIn)
    {
    }

    SurfaceDifferentials
    SurfaceDifferentials::placed(const MFloat4x4& transposeInverseMatrix, const Float4& normal) const noexcept
    {
        // A gradient goes over as a normal does, by the transposed inverse. The curvature is a turn of the normal per
        // way along the surface: the matrix scales a unit along the normal by 1 / |T n| (T the transposed inverse) and
        // the surface's area by |T n| / |det T| (Nanson's formula), so a height over the surface per the squared way
        // along it, which the curvature is twice of, by |det T| / |T n|^2.
        const auto placedNormal = transposeInverseMatrix * normal;
        const auto determinant =
            dot3v(cross3(transposeInverseMatrix.row0, transposeInverseMatrix.row1), transposeInverseMatrix.row2);
        const auto scale = abs(determinant) / dot3v(placedNormal, placedNormal);
        return {
            zeroW(transposeInverseMatrix * uGradient), zeroW(transposeInverseMatrix * vGradient), curvature * x(scale)
        };
    }
}
