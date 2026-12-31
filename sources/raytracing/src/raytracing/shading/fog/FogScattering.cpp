#include "raytracing/shading/fog/FogScattering.h"
#include "../../../stdafx.h"

namespace raytracer
{
    FogScattering::FogScattering() noexcept
        : transmittance(One<Float>()), light(spectral::Spectrum::zero()), expected(), depth(), middle(),
          before(spectral::Spectrum::zero())
    {
    }
}
