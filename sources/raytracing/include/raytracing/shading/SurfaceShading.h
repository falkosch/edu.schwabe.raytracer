#pragma once

#include "SubsurfaceMethod.h"
#include "spectral/spectrum.h"

namespace raytracer
{
    using namespace vectorization;

    struct SurfaceShading
    {
        spectral::Spectrum diffusion;

        spectral::Spectrum reflectance;

        spectral::Spectrum specular;

        spectral::Spectrum transmittance;

        Float4 roughness;

        Float4 refractionEta;

        // A dispersive dielectric's refraction index at each of the context's wavelengths (spectral::Dispersion),
        // relative to the medium outside as refractionEta's y, where dispersive; refractionEta keeps its index at the
        // d line for what doesn't depend on the wavelength
        spectral::SpectralVector refractionIndices{One<spectral::SpectralVector>()};
        bool dispersive{};

        spectral::Spectrum emittance;

        // Subsurface scattering: the mean free paths of the light inside (scene units, per wavelength), over which
        // the diffusion spreads the light that enters around a hit (brdf::BurleyProfile); 0 for none, Lambert's
        // diffusion at the hit
        spectral::Spectrum subsurface{spectral::Spectrum::zero()};

        // how the light scatters over them, and for a random walk the anisotropy of its phase function (Henyey and
        // Greenstein's g: the mean cosine of a scattering's turn, 0 evenly, above it forwards)
        SubsurfaceMethod subsurfaceMethod{SubsurfaceMethod::Profile};
        Float subsurfaceAnisotropy{};

        // Thin translucency: the share of the diffuse light that leaves on the other side of a thin surface (a leaf,
        // paper, a lampshade), which the far side's lights and diffuse rays bring; 0 for none
        spectral::Spectrum translucency{spectral::Spectrum::zero()};

        // A measured metal's reflectance at F82-tint's edge (brdf::SpecularFresnel::EdgeCosine), where edged: its
        // Fresnel reflectance is F82-tint's between the specular channel (F0) and it, else Schlick's
        spectral::Spectrum specularEdge{spectral::Spectrum::zero()};
        bool edged{};

        SurfaceShading() noexcept;

        SurfaceShading(
            const spectral::Spectrum& diffusion, const spectral::Spectrum& reflectance,
            const spectral::Spectrum& specular, const Float4& roughness,
            const spectral::Spectrum& transmittance, const Float4& refractionEta,
            const spectral::Spectrum& emittance
        ) noexcept;
    };
}
