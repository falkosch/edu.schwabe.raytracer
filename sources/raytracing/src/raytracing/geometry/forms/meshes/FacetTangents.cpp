#include "raytracing/geometry/forms/meshes/FacetTangents.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    FacetTangents::FacetTangents(const Float4& v0, const Float4& v1, const Float4& v2, const Float side) noexcept
        : first(replaceW(v0, side)), toSecond(zeroW(v1 - v0)), toThird(zeroW(v2 - v0))
    {
    }

    Float4 FacetTangents::at(const Float4& u, const Float4& v) const noexcept
    {
        return multiplyAdd(v, toThird, multiplyAdd(u, toSecond, first));
    }
}
