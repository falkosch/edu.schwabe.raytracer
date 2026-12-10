#pragma once

#include "../common/RGBS.h"

#include "PointLightLanes.h"
#include "spectral/conversion.h"
#include "spectral/smits.h"
#include "spectral/spectrum.h"
#include "spectral/wavelengths.h"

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

        // The width of the band each wavelength stands for (nm): three sub-samples' strata, at most DELTA_LAMBDA (a
        // preview's 50 nm, a full render's 50 / 3). Lights of banded spectra (lamps' lines, narrow bands) give their
        // mean over it (CumulativeSpectrum::meanAt), so that a line lights the sub-samples whose wavelengths lie within
        // half a band of it (three of a full render's nine), in every pixel
        Float bandwidth;

        // Per wavelength, at most 1: a white light's radiance (D65) per that of the banded light of the same luminance
        // whose radiance there is highest, where it is higher (a lamp's line, a narrow band; in a full render a line's
        // light lies in three sub-samples, at a third of the sub-samples' count times its share). The firefly clamp
        // (RaytraceBaseParameters::glossyClamp) weighs a ray's spectrum by it (spectral::limitPeak), so that it limits
        // a line's light as it limits white light of that luminance, not by its peak: in the Lamps scene it took 1.5 to
        // 3 times as much light from a line's niche as from a white one in previews, up to 3.5 times in full renders,
        // and now about as much (a white's rays may peak in a line's lane a little higher too). 1 at every wavelength
        // without banded lights
        spectral::Spectrum clampWeights;

        // How much higher a banded light's peak is here than over DELTA_LAMBDA, 1 at least: a full render's narrow
        // bands carry a line's light in three of its nine sub-samples (adaptive sampling's paired errors)
        Float lineConcentration;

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
        explicit SpectralContext(Float heroLambda, Float bandwidth = spectral::DELTA_LAMBDA) noexcept;

        SpectralContext(
            Float heroLambda, const RGBS& ambientLight, const std::vector<std::unique_ptr<LightInfo>>& lights,
            Float bandwidth = spectral::DELTA_LAMBDA
        );

        // The light's emitted spectrum at the context's wavelengths (sampleEmitter, over the bandwidth), through its
        // gel: lightEmittance's, and what a glowing object of a light with a spectrum of its own shows
        [[nodiscard]] spectral::Spectrum emittanceOf(const LightInfo& light) const noexcept;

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
