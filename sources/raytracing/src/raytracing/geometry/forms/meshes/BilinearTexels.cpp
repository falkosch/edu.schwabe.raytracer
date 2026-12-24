#include "raytracing/geometry/forms/meshes/BilinearTexels.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    BilinearTexels::BilinearTexels(
        const Float4& texCoords, const Float4& resolutionf, const Int4& resolutioni
    ) noexcept
    {
        using Lane = Int4::ValueType;

        // between the texel centers, wrapped around
        const Float4 uv = (texCoords * resolutionf - Half<Float4>()) % resolutionf;
        const Float4 cell = floor(uv);
        const Float4 partialArea = uv - cell;

        // column and row of the texel and of its successor; one at the resolution (the successor of the last texel,
        // or rounding in the modulo) goes back to 0, and the clamp keeps every index within the image
        const Int4 corners =
            xyxy(convert<Int4>(cell)) + Int4(Zero<Lane>(), Zero<Lane>(), One<Lane>(), One<Lane>());
        const Int4 wraps = (corners >= resolutioni) & resolutioni;
        const Int4 texel = clamp(corners - wraps, Zero<Int4>(), resolutioni - One<Int4>());

        const Int4 rows = swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::W, VectorIndices::W>(texel);
        const Int4 columns = swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::X, VectorIndices::Z>(texel);
        indices = rows * xxxx(resolutioni) + columns;

        // (1 - fx, 1 - fy, fx, fy): each texel's share along the row times its share across the rows
        const Float4 shares = xy_xy(One<Float4>() - partialArea, partialArea);
        weights = swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::X, VectorIndices::Z>(shares)
            * swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::W, VectorIndices::W>(shares);
    }
}
