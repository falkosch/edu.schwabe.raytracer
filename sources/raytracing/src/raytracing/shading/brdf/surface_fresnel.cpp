#include "raytracing/shading/brdf/surface_fresnel.h"
#include "../../../stdafx.h"

#include "raytracing/shading/DispersedIndices.h"
#include "raytracing/shading/SurfaceShading.h"

namespace raytracer::brdf
{
    SpecularFresnel surfaceFresnel(
        const SurfaceShading& surface, const bool transmissive, const Float4& interfaceEta,
        const DispersedIndices& dispersed
    ) noexcept
    {
        if (transmissive)
        {
            return surface.dispersive
                ? SpecularFresnel::dispersiveInterface(
                      surface.reflectance.data, interfaceEta, dispersed.itoT, dispersed.ttoI
                  )
                : SpecularFresnel::dielectricInterface(surface.reflectance.data, interfaceEta);
        }
        return surface.edged
            ? SpecularFresnel::opaque(surface.reflectance.data, surface.specular.data, surface.specularEdge.data)
            : SpecularFresnel::opaque(surface.reflectance.data, surface.specular.data);
    }
}
