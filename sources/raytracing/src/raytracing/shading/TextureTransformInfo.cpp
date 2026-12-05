#include "raytracing/shading/TextureTransformInfo.h"
#include "../../stdafx.h"

namespace raytracer
{
    TextureTransformInfo::TextureTransformInfo() noexcept : scale(One<Float>()), rotation()
    {
    }
}