#include "raytracing/shading/TextureTransformInfo.h"
#include "../../stdafx.h"

namespace raytracer
{
    TextureTransformInfo::TextureTransformInfo() noexcept : translation(), scale(One<Float>()), rotation()
    {
    }
}