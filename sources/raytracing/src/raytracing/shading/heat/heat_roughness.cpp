#include "raytracing/shading/heat/heat_roughness.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float heatRoughness(const Float roughness) noexcept
    {
        // 4 pi deviation / wavelength per alpha: 4 pi (10 / 2) / 10
        const auto phase = Two<Float>() * Pi<Float>() * roughness;
        return roughness * (One<Float>() - std::exp(-phase * phase));
    }
}
