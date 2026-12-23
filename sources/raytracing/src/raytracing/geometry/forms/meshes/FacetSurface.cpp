#include "raytracing/geometry/forms/meshes/FacetSurface.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    FacetSurface::FacetSurface() noexcept = default;

    namespace
    {
        // { x, y, z of the normal, x of the texture coordinates }
        [[nodiscard]] Float4 normalAndU(const Float4& normal, const Float4& texCoords) noexcept
        {
            return blend<false, false, false, true>(normal, xxxx(texCoords));
        }
    }

    FacetSurface::FacetSurface(
        const FacetNormals& smoothNormals, const FacetTexCoords4& texCoords, const Float4& planeNormal
    ) noexcept
        : first(normalAndU(smoothNormals.v0, texCoords.v0)),
          toSecond(normalAndU(smoothNormals.v1, texCoords.v1) - first),
          toThird(normalAndU(smoothNormals.v2, texCoords.v2) - first),
          // { v0, v1 - v0, v2 - v0, length }
          vAndNormalLength(
              xz_xz(
                  xy_xy(yyyy(texCoords.v0), yyyy(texCoords.v1 - texCoords.v0)),
                  xy_xy(yyyy(texCoords.v2 - texCoords.v0), length3v(planeNormal))
              )
          )
    {
    }

    void FacetSurface::setNormals(const FacetNormals& smoothNormals, const Float4& planeNormal) noexcept
    {
        // the texture coordinates' lanes stay
        toSecond = blend<false, false, false, true>(smoothNormals.v1 - smoothNormals.v0, toSecond);
        toThird = blend<false, false, false, true>(smoothNormals.v2 - smoothNormals.v0, toThird);
        first = blend<false, false, false, true>(smoothNormals.v0, first);
        vAndNormalLength = blend<false, false, false, true>(vAndNormalLength, length3v(planeNormal));
    }
}
