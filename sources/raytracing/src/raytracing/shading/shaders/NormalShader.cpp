#include "raytracing/shading/shaders/NormalShader.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float NormalShader::hiddenSlopes(const ObjectShader&, const FacetIntersection&) const noexcept
    {
        return Zero<Float>();
    }
}
