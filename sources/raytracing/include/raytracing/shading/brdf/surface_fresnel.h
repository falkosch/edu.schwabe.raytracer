#pragma once

#include "SpecularFresnel.h"

namespace raytracer
{
    struct DispersedIndices;
    struct SurfaceShading;
}

namespace raytracer::brdf
{
    using namespace vectorization;

    // The one Fresnel reflectance of a hit's whole specular lobe, its highlights and reflections alike: Schlick's of
    // the specular channel on an opaque surface (a measured metal's with its edge term), the indices' at a dielectric
    // interface (transmissive; interfaceEta with the side the ray comes from first, dispersed the same per wavelength
    // where the surface is dispersive), times the reflectance channel as the lobe's weight. Without a film
    // (SpecularFresnel::filmed)
    [[nodiscard]] SpecularFresnel surfaceFresnel(
        const SurfaceShading& surface, bool transmissive, const Float4& interfaceEta, const DispersedIndices& dispersed
    ) noexcept;
}
