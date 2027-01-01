#pragma once

#include "../common/RGBS.h"

#include "PointLightLanes.h"
#include "PointLightTree.h"
#include "fog/FogContext.h"
#include "heat/HeatContext.h"
#include "sky/air_depth.h"
#include "spectral/RGBUpsampling.h"
#include "spectral/SignalContext.h"
#include "spectral/spectrum.h"
#include "spectral/WavelengthRange.h"
#include "spectral/wavelengths.h"

#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class CausticMap;
    class CausticNets;
    struct LightInfo;
    struct SpotLightGeometry;

    class SkyCourse;

    namespace spectral
    {
        struct CumulativeSpectrum;
        class SensorResponse;
    }

    // Spectral data that depends only on a hero wavelength and the scene's lights. Every ray of a path keeps the hero
    // wavelength of its primary ray, and that depends only on the pixel sub-sample, so the raytracer builds one context
    // per sub-sample and frame. Rays refer to it instead of re-deriving wavelengths, RGB upsampling bases and light
    // spectra at every hit.
    struct SpectralContext
    {
        using SpectrumList = std::vector<spectral::Spectrum, AlignedAllocator<spectral::Spectrum>>;

        // The wavelengths the frame samples: the observer's or its sensor's
        spectral::WavelengthRange range;

        // The 8 hero-sampled wavelengths
        Float8 wavelengths;

        // The wavelengths and D65 for RGB-to-spectrum upsampling (Jakob and Hanika's sigmoid spectra)
        spectral::RGBUpsampling upsampling;

        // What takes path radiance to the image: the colour matching functions at the wavelengths, or the responses of
        // the frame's sensor
        spectral::SignalContext signal;

        // Upsampled ambient light; zero for a context without scene lighting
        spectral::Spectrum ambient;

        Float heroLambda;

        // The half-width of the tent each wavelength stands for (nm): two of the frame's strata (its sub-samples' and
        // pixel contexts'), at most a step of the range (a full render's 50 / 4.5, a preview's 12.5, 50 for a single
        // stratum). Lights of banded spectra (lamps' lines, narrow bands) give their mean weighted by it
        // (CumulativeSpectrum::meanAt), so that a line lights the strata whose wavelengths lie within the half-width of
        // it by their distance (about four of a full render's nine sub-samples, of a preview's eight pixel contexts),
        // and every pixel all of its light. In a preview for a sensor of one channel a step, so that every pixel
        // context has all of a line's light, which is then as bright as the sensor sees it
        Float bandwidth;

        // Per wavelength, at most 1: a white light's radiance (D65) per that of the banded light of the same luminance
        // whose radiance there is highest, where it is higher (a lamp's line, a narrow band; a line's light lies in the
        // few strata whose tents hold it, SpectralContext::bandwidth). The firefly clamp
        // (RaytraceBaseParameters::glossyClamp) weighs a ray's spectrum by it (spectral::limitPeak), so that it limits
        // a line's light as it limits white light of that luminance, not by its peak: in the Lamps scene it took 1.5 to
        // 3 times as much light from a line's niche as from a white one in previews, up to 3.5 times in full renders,
        // and now about as much (a white's rays may peak in a line's lane a little higher too). 1 at every wavelength
        // without banded lights. The colour spectra that are light (SceneShader::addColorSpectrum: an emissive
        // material's lamp, the ambient light's, a background's) count as they do. To a sensor, by what it sees of the
        // light in place of the luminance (SensorResponse::brightnessOf)
        spectral::Spectrum clampWeights;

        // How much higher a banded light's peak is here than over a step of the range, 1 at least: the narrow tents of
        // a full render or a preview carry a line's light in a few of its strata (adaptive sampling's paired errors,
        // the irradiance records' contexts kept apart, the denoiser's contexts compared apart). The colour spectra that
        // are light count too
        Float lineConcentration;

        // Per wavelength, at most 1: how visible it is (spectral::visibilityAt, the largest of the colour matching
        // functions there, each per its own peak; SensorResponse::visibilityAt), per the most visible of the context's
        // wavelengths
        spectral::SpectralVector visibility;

        // A spectrum's largest value weighed by the visibility of its wavelengths: a flat spectrum's value, less where
        // a spectrum peaks where the eye sees little. The sample budgets and the cutoffs of dim rays read reflectances
        // by it (the glossy, diffuse and translucent rays, the subsurface samples, the transmission). By their largest
        // value, the sigmoid spectra of near greys, which rise at the ends of the visible range (the Showcase's marble,
        // linear [0.75, 0.70, 0.69], to 0.86 at 779 nm), took the Showcase 3 to 13 % more rays than Smits' spectra had
        // and 6 % more CPU time, at the same image; by it the Showcase takes 5 % less, about as much as with Smits'
        // spectra, at 0.8 % more noise. Weighed by the functions' sum (z-bar's peak dominates: the gold bunny 8 %
        // noisier) or by luminance (y-bar alone: the Cornell box's red wall 11.5 % noisier), colours lost rays they
        // show
        [[nodiscard]] Float visibleMax(const spectral::SpectralVector& spectrum) const noexcept;

        // Per wavelength, how far a surface's colour beyond the visible takes the place of its visible one
        // (spectral::nearInfraredShare, ultravioletShare); 0 to the observer
        spectral::SpectralVector nearInfraredShare;
        spectral::SpectralVector ultravioletShare;

        // Emitted spectrum of each light, in SceneShader::getLights() order; empty for a context without scene lighting
        SpectrumList lightEmittance;

        // The plain point lights among them in lanes of 8, with their emittance summed over the wavelengths: for the
        // picks among many point lights
        PointLightLanes pointLights;
        // the tree over them, where they are many (the picks among them at the hits of diffuse rays)
        PointLightTree pointLightTree;

        // The fog's albedos and the lights as its samples are picked by them; empty without fog
        FogContext fog;

        // The air of the background's sky at the wavelengths, and its molecules and its haze where the eye sees best
        // (yellow-green, the same in all contexts); none without a sky
        sky::AirDepth air{Zero<Float8>(), Zero<Float8>()};
        Float2 yellowGreenAir{};

        // A directional light's disc that shows in the background (LightInfo::showsDisc): its direction, the squared
        // chord between its middle's and its rim's unit directions (4 sin^2 of half its angular radius, chordSquaredOf:
        // a direction lies in the disc where its chord to the middle is shorter; by the cosine of the angle, which has
        // no digits for half a degree in single precision, the sun's disc was up to 1 % too large or small), its
        // radiance, the emittance spread evenly over its cone, and how far away it is
        // (LightInfo::discDistance). A sun's (LightInfo::limbDarkened) has its limb darkening at the wavelengths too
        // (sky::HosekWilkieSky::limbDarkening), which the radiance is the mean of, and 1 / sin^2 of its angular radius;
        // 0 for a disc that is evenly bright
        struct Disc
        {
            Float4 direction;
            Float chordSquared;
            spectral::Spectrum radiance;
            Float distance;
            Float inverseSineSquared{};
            std::array<spectral::SpectralVector, 6> darkening{};
        };
        std::vector<Disc, AlignedAllocator<Disc>> discs;

        // The squared chord across the angular radius of a directional light's disc (Disc::chordSquared)
        [[nodiscard]] static Float chordSquaredOf(const LightInfo& light) noexcept;

        // Whether the lights' spectra are what they radiate in all, with the infrared beyond the range
        // (LightInfo::infrared): a radiometer's context, which tells how much their light warms (HeatContext::getLight)
        bool radiometric{};

        // Where the light warms what follows it late: the sky and its sun are those of the time that is looked for
        // (SkyCourse), so that a hit's lighting (SceneShader::sampleLighting) leaves them out; nullptr else
        const SkyCourse* skyCourse{};

        // What a thermal camera's context has in the place of all light (SceneShader::createSpectralContext): objects
        // glow by their temperatures. None for the observer and the sensors of light
        std::optional<HeatContext> heat;

        // The light that the scene's glass and mirrors throw on its surfaces, which a render with caustic photons
        // (RaytraceBaseParameters::causticPhotons) traced before its passes; nullptr without. Where it is set, glass
        // that bends the light blocks the lights' shadow rays, and the rays leave that light to it
        const CausticMap* caustics{};

        // The nets of light that the waves of the scene's water throw on what lies in it, which a lamp's shadow rays
        // take into account as they leave the water; nullptr without such water
        const CausticNets* causticNets{};

        // The scene's colour spectra (measured reflectances and transmittances, SceneShader::addColorSpectrum) at the
        // context's wavelengths, each the mean over its tent (CumulativeSpectrum::meanAt, as the lamps' spectra), in
        // the scene's order; empty for a context without the scene
        SpectrumList colorSpectra;

        // Wavelength-dependent data only, without scene lighting. sensor: what sees the scene in the observer's place
        // (nullptr: the observer), whose range the hero wavelength lies in
        explicit SpectralContext(
            Float heroLambda, Float bandwidth = spectral::DELTA_LAMBDA, const spectral::SensorResponse* sensor = nullptr
        ) noexcept;

        SpectralContext(
            Float heroLambda, const RGBS& ambientLight, const std::vector<std::unique_ptr<LightInfo>>& lights,
            Float bandwidth = spectral::DELTA_LAMBDA,
            const std::vector<std::shared_ptr<const spectral::CumulativeSpectrum>>& colorSpectraIn = {},
            const std::vector<Float>& colorLightLuminances = {}, const spectral::SensorResponse* sensor = nullptr
        );

        // The light's emitted spectrum at the context's wavelengths (sampleEmitter, over the bandwidth), through its
        // gel (its transmittance's mean over the tents where it has one, LightInfo::gelSpectrum, else its RGB's
        // reflectance spectrum): lightEmittance's, and what a glowing object of a light with a spectrum of its own
        // shows
        [[nodiscard]] spectral::Spectrum emittanceOf(const LightInfo& light) const noexcept;

        // A colour spectrum by its index in colorSpectra: 1 at every wavelength beyond them (a context without the
        // scene's)
        [[nodiscard]] spectral::Spectrum colorSpectrum(UInt_32 index) const noexcept;

        // A spot's mirrored hull's reflectance per bounce at the context's wavelengths: a measured reflector's mean
        // over the tents within [0, 1] (SpotLightGeometry::hullSpectrum), else its RGB's reflectance spectrum
        [[nodiscard]] spectral::Spectrum hullReflectanceOf(const SpotLightGeometry& spot) const noexcept;

        // Upsamples an RGB light to a Spectrum at the context's wavelengths: an emittance, a background's radiance, the
        // ambient light; white is D65 of luminance 1 (spectral::rgbToIlluminant).
        spectral::Spectrum fromRGB(const Float4& rgb) const noexcept;

        // Upsamples RGB absorption lengths (the transmittance channel) to a Spectrum at the context's wavelengths.
        // Lengths don't mix across wavelengths as light does, transmittances do: the colour that white light has after
        // a reference distance (exp(-distance / length) per channel) is upsampled as a reflectance, within [0, 1]
        // (white is clear at every wavelength, grey lengths stay what they are), and gives the lengths back
        // (-distance / ln). The reference is rgb's w where it is above 0 (the distance a
        // colour was picked for), else the largest length. A length of 0 is opaque, an infinite one clear.
        spectral::Spectrum absorptionLengthsFromRGB(const Float4& rgb) const noexcept;

        // The absorption lengths per wavelength of a transmittance spectrum, what white light has left after the
        // reference distance (above 0): -reference / ln, within [0, 1] first; 0 opaque, 1 clear (an infinite length).
        // For a measured absorption colour (ObjectShader::Material::transmittanceSpectrum)
        spectral::Spectrum absorptionLengthsOf(const spectral::Spectrum& transmittance, Float reference) const noexcept;

        // Upsamples the RGB mean free paths of subsurface scattering (a distance times a tint) to a Spectrum at the
        // context's wavelengths, without an upper bound (spectral::rgbToUnbounded: grey lengths stay what they are).
        spectral::Spectrum meanFreePathsFromRGB(const Float4& rgb) const noexcept;

        // Upsamples an RGB reflectance (the diffusion, reflectance and specular channels) to a Spectrum within [0, 1]
        // at the context's wavelengths, white 1 (spectral::rgbToReflectance).
        spectral::Spectrum reflectanceFromRGB(const Float4& rgb) const noexcept;

        // A prepared colour's spectrum at the context's wavelengths (spectral::reflectanceColour, unboundedColour):
        // what reflectanceFromRGB and meanFreePathsFromRGB give for its RGB, bit for bit; as a light, fromRGB's
        spectral::Spectrum fromColour(const Float4& colour) const noexcept;
        spectral::Spectrum lightFromColour(const Float4& colour) const noexcept;

        // RGB absorption lengths prepared where they stay the same (a material's constant transmittance): the colour
        // that white light has after the reference distance as a prepared reflectance colour, and that distance;
        // opaque where every length is 0
        struct AbsorptionColour
        {
            Float4 colour;
            Float reference{};
            bool opaque{};
        };

        [[nodiscard]] static AbsorptionColour absorptionColourOf(const Float4& rgb) noexcept;

        // What absorptionLengthsFromRGB gives for the lengths, bit for bit
        spectral::Spectrum absorptionLengthsOfColour(const AbsorptionColour& absorption) const noexcept;

        // The radiance of the disc that a unit direction points into (none: black), the nearest one's, and how far away
        // it is; of several at one distance (those of lights that have none) their sum. A sun's by where on the disc
        // the direction lies: darker and redder towards the rim
        [[nodiscard]] std::pair<spectral::Spectrum, Float> discRadiance(const Float4& direction) const noexcept;
    };
}
