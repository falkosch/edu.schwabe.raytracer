#include "raytracing/shading/LightShading.h"
#include "../../stdafx.h"

namespace raytracer
{
    LightShading::LightShading() noexcept = default;

    LightShading::LightShading(const spectral::Spectrum& ambientIn) noexcept : ambient(ambientIn)
    {
    }
}
