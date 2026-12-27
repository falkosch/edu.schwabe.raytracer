#pragma once

#include "shading/spectral/spectrum.h"

namespace raytracer
{
    using namespace vectorization;

    // A record of the irradiance cache (IrradianceCache): the irradiance that diffuse rays gathered at a point (as
    // Raytracer::traceDiffuseReflection adds it to the diffuse lighting, at the wavelengths of the record's spectral
    // context), the point's normal, and the record's radius R: the harmonic mean distance of the rays' hits. A radius
    // of 0 is no record. The neighbours see that radius as it is; the one the record is valid by has bounds:
    // clampedRadius, what the neighbours' surroundings leave of it (IrradianceCache sets it), and minRadius and
    // maxRadius, spans of pixels (at least a pixel or so; a coarse grid's records stay local), which say nothing about
    // the distance of the surroundings. context is the index of the cache's spectral context whose wavelengths the
    // irradiance is at.
    struct IrradianceRecord
    {
        Float4 position;
        Float4 normal;
        spectral::Spectrum irradiance;
        Float radius;
        Float clampedRadius;
        Float minRadius;
        Float maxRadius;
        ASizeT context;

        IrradianceRecord() noexcept;

        // The radius the record is valid by: R, at most clampedRadius, at least minRadius and at most maxRadius
        [[nodiscard]] Float validRadius() const noexcept;
    };
}
