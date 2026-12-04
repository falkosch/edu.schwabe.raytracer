#include "raytracing/geometry/TransformInfo.h"
#include "../../stdafx.h"

namespace raytracer
{
    TransformInfo::TransformInfo() noexcept : translation(), rotation(), scale(One<Float>())
    {
    }
}