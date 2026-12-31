#pragma once

#include "geometry/SceneIntersection.h"
#include "geometry/SurfaceDifferentials.h"

#include "shading/LightShading.h"
#include "shading/RayCone.h"
#include "shading/SurfaceShading.h"
#include "shading/brdf/SpecularFresnel.h"
#include "shading/spectral/wavelengths.h"

#include <optional>

namespace raytracer
{
    using namespace vectorization;

    struct BRDFParameters
    {
        // Ray-scene intersection point
        SceneIntersection intersection;

        // Its smoothed normal without the bumps of the material's normal channel
        Float4 unbentNormal;

        // Material properties at intersection
        SurfaceShading surface;

        // Lighting contributions at intersection
        LightShading lighting;

        // The Fresnel reflectance of the specular lobe (its weight included), for highlights and reflections alike
        brdf::SpecularFresnel fresnel;

        // The specular lobe's reflectance towards the viewer at the smooth surface per wavelength [0,1]: the mirror
        // reflection's weight, and 1 minus the transmission's
        spectral::SpectralVector reflectanceCoefficient;

        // The diffuse base under the specular lobe (Kelemen and Szirmay-Kalos 2001): what the lobe leaves of the light
        // at the view direction, per what it leaves of light from all directions (1 without a lobe). The diffuse light
        // carries what the lobe leaves at its directions already (SceneShader::sampleLighting,
        // Raytracer::traceDiffuseReflection), so that the diffusion reflects at most what the lobe leaves.
        spectral::SpectralVector diffuseCoupling;

        // Subsurface scattering where the hit gathers indirect light: that at the points where the light enters,
        // weighed as the points are, from the irradiance records that cover them and from a diffuse ray of their own
        // where none does (entryIndirect: an irradiance), and the share of the points that have it (entryCoverage);
        // the hit's own indirect light stands in for the rest (points lost to a wavelength)
        spectral::SpectralVector entryIndirect{Zero<spectral::SpectralVector>()};
        spectral::SpectralVector entryCoverage{Zero<spectral::SpectralVector>()};
        bool entriesCovered{false};

        // Beer-Lambert absorption weight per wavelength
        spectral::SpectralVector fractionTransmitted;

        // Direction of transmitted ray
        Float4 transmissionDirection;

        // Distance from ray origin to intersection
        Float viewDistance;

        // The ray's cone from the intersection on, as it arrives there, once something asked for it
        std::optional<RayCone> cone;

        // How the surface goes on around the intersection, once a footprint on it was asked for
        std::optional<SurfaceDifferentials> differentials;

        BRDFParameters() noexcept;
    };
}
