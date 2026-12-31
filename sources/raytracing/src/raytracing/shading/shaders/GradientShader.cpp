#include "raytracing/shading/shaders/GradientShader.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float GradientShader::hiddenSlopes(const ObjectShader&, const FacetIntersection&) const noexcept
    {
        return Zero<Float>();
    }
}
