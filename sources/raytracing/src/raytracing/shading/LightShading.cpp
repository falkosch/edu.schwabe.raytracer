#include "raytracing/shading/LightShading.h"
#include "../../stdafx.h"

namespace raytracer
{
    LightShading::LightShading() noexcept : ambient(), diffuse(), specular(), reflected(), transmitted()
    {
    }

    LightShading::LightShading(const spectral::Spectrum& ambientIn) noexcept
        : ambient(ambientIn), diffuse(), specular(), reflected(), transmitted()
    {
    }
}
