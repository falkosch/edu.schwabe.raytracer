#pragma once

#include "../common/RGBS.h"

#include "PointLightLanes.h"
#include "spectral/conversion.h"
#include "spectral/smits.h"
#include "spectral/spectrum.h"

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;

    // Spectral data that depends only on a hero wavelength and the scene's lights. Every ray of a path keeps the hero
    // wavelength of its primary ray, and that depends only on the pixel sub-sample, so the raytracer builds one context
    // per sub-sample and frame. Rays refer to it instead of re-deriving wavelengths, RGB upsampling bases and light
    // spectra at every hit.
    struct SpectralContext
    {
        using SpectrumList = std::vector<spectral::Spectrum, AlignedAllocator<spectral::Spectrum>>;

        // The 8 hero-sampled wavelengths
        Float8 wavelengths;

        // Smits basis spectra at the wavelengths, for RGB-to-spectrum upsampling
        spectral::SmitsBasis smitsBasis;

        // Colour-matching functions at the wavelengths, for projecting path radiance to XYZ
        spectral::XYZContext xyz;

        // Upsampled ambient light; zero for a context without scene lighting
        spectral::Spectrum ambient;

        Float heroLambda;

        // Emitted spectrum of each light, in SceneShader::getLights() order; empty for a context without scene lighting
        SpectrumList lightEmittance;

        // The plain point lights among them in lanes of 8, with their emittance summed over the wavelengths: for the
        // picks among many point lights
        PointLightLanes pointLights;

        // A directional light's disc that shows in the background (LightInfo::showsDisc): its direction, the cosine of
        // its angular radius and its radiance, the emittance spread evenly over its cone
        struct Disc
        {
            Float4 direction;
            Float cosine;
            spectral::Spectrum radiance;
        };
        std::vector<Disc, AlignedAllocator<Disc>> discs;

        // Wavelength-dependent data only, without scene lighting.
        explicit SpectralContext(Float heroLambda) noexcept;

        SpectralContext(
            Float heroLambda, const RGBS& ambientLight, const std::vector<std::unique_ptr<LightInfo>>& lights
        );

        // Upsamples an RGB light to a Spectrum at the context's wavelengths: an emittance, a background's radiance, the
        // ambient light; white is D65 of luminance 1 (spectral::rgbToIlluminant).
        spectral::Spectrum fromRGB(const Float4& rgb) const noexcept;

        // Upsamples RGB absorption lengths (the transmittance channel) to a Spectrum at the context's wavelengths.
        // Lengths don't mix across wavelengths as light does, transmittances do: the colour that white light has after
        // a reference distance (exp(-distance / length) per channel) is upsampled per white's spectrum, within [0, 1]
        // (white is clear at every wavelength, grey lengths stay what they are), and gives the lengths back
        // (-distance / ln). The reference is rgb's w where it is above 0 (the distance a
        // colour was picked for), else the largest length. A length of 0 is opaque, an infinite one clear.
        spectral::Spectrum absorptionLengthsFromRGB(const Float4& rgb) const noexcept;

        // Upsamples the RGB mean free paths of subsurface scattering (a distance times a tint) to a Spectrum at the
        // context's wavelengths, by Smits' spectra as they are (spectral::rgbToSpectrum).
        spectral::Spectrum meanFreePathsFromRGB(const Float4& rgb) const noexcept;

        // Upsamples an RGB reflectance (the diffusion, reflectance and specular channels) to a Spectrum within [0, 1]
        // at the context's wavelengths, white at about 1 (spectral::rgbToReflectance).
        spectral::Spectrum reflectanceFromRGB(const Float4& rgb) const noexcept;

        // The radiance of the discs that a unit direction points into (none: black)
        [[nodiscard]] spectral::Spectrum discRadiance(const Float4& direction) const noexcept;
    };
}
