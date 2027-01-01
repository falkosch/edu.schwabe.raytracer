#include "raytracing/shading/RayMedium.h"
#include "../../stdafx.h"

#include "raytracing/common/RefractionIndices.h"
#include "raytracing/shading/SurfaceShading.h"

namespace raytracer
{
    namespace
    {
        // The surface's own index per wavelength, relative to what its refractionEta is relative to
        [[nodiscard]] spectral::SpectralVector indicesOf(const SurfaceShading& surface) noexcept
        {
            return surface.dispersive ? surface.refractionIndices
                                      : spectral::SpectralVector(y(surface.refractionEta));
        }
    }

    RayMedium RayMedium::of(const ASizeT id, const SurfaceShading& surface, const RayMedium* const around) noexcept
    {
        RayMedium medium;
        medium.id = id;
        medium.index = y(surface.refractionEta);
        medium.dispersive = surface.dispersive;
        medium.indices = indicesOf(surface);
        medium.absorptionLengths = surface.transmittance.data;
        // (a branch: few objects are entered from inside another)
        if (around)
        {
            medium.index *= around->index;
            medium.indices = medium.indices * around->indices;
        }
        return medium;
    }

    void RayMedium::surround(SurfaceShading& surface) const noexcept
    {
        if (surface.dispersive || dispersive)
        {
            surface.refractionIndices = indicesOf(surface) / indices;
            surface.dispersive = true;
        }
        surface.refractionEta = RefractionIndices::refractionEta(index, y(surface.refractionEta));
    }
}
