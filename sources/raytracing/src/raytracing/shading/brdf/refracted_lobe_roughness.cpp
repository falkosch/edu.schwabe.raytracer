#include "raytracing/shading/brdf/refracted_lobe_roughness.h"
#include "../../../stdafx.h"

namespace raytracer::brdf
{
    Float refractedLobeRoughness(const Float roughness, const Float etaRatio) noexcept
    {
        return roughness * Half<Float>() * vectorization::abs(One<Float>() - etaRatio);
    }
}
