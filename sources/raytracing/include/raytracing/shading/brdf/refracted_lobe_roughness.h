#pragma once

#include <vectorization.h>

namespace raytracer::brdf
{
    using namespace vectorization;

    // A microfacet tilted by an angle turns the refracted ray by about |1 - eta| times it (eta the ratio of the
    // refraction indices), the reflected one by twice it: the refracted lobe is as wide as a reflected lobe of this
    // roughness
    [[nodiscard]] Float refractedLobeRoughness(Float roughness, Float etaRatio) noexcept;
}
