#include "raytracing/shading/SpectralContext.h"
#include "../../stdafx.h"

#include "raytracing/shading/EmitterSPD.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/SpotLightGeometry.h"
#include "raytracing/shading/heat/radiometer.h"
#include "raytracing/shading/sky/HosekWilkieSky.h"
#include "raytracing/shading/spectral/CumulativeSpectrum.h"
#include "raytracing/shading/spectral/SensorResponse.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/invisible_share.h"
#include "raytracing/shading/spectral/wavelengths.h"

namespace raytracer
{
    namespace
    {
        [[nodiscard]] Float8 visibilityOf(
            const spectral::SensorResponse* const sensor, const Float8& wavelengths
        ) noexcept
        {
            return sensor ? sensor->visibilityAt(wavelengths) : spectral::visibilityAt(spectral::cmfAt(wavelengths));
        }

        // How bright the sensor sees a light's spectrum; 0 for the observer, who has the light's luminance
        [[nodiscard]] Float brightnessTo(
            const spectral::SensorResponse* const sensor, const spectral::CumulativeSpectrum* const spectrum
        ) noexcept
        {
            return sensor && spectrum ? sensor->brightnessOf(*spectrum) : Zero<Float>();
        }

        // How far a light exceeds white light of its brightness, per wavelength: its radiance there, per the
        // brightness that the observer (its luminance) or the sensor (brightnessTo) sees of its spectrum; 1 where they
        // see none
        [[nodiscard]] Float8 excessOf(
            const Float8& radiance, const Float8& white, const Float brightness, const Float luminance,
            const spectral::SensorResponse* const sensor
        ) noexcept
        {
            if (!sensor)
            {
                return radiance / (white * Float8(luminance));
            }
            // (white light of luminance 1 per what the sensor sees of it)
            const auto whites = sensor->whiteBrightness();
            const auto reference = white * Float8(whites > Zero<Float>() ? brightness / whites : Zero<Float>());
            const auto seen = reference > Zero<Float8>();
            return select(seen, radiance / select(seen, reference, One<Float8>()), One<Float8>());
        }

        // The factor of a light's spectrum, given as its mean over tents of a whole step of the range, to a sensor of
        // one channel: with it a white surface has the brightness that the sensor sees of the spectrum, whichever
        // wavelengths the context has. A line between two of them takes part in both, but by their responses, not by
        // that at the line: what neighbouring pixels saw of a narrow band differed by that. 1 where the tents are
        // narrower (the contexts' own shares of a line are apart then), for the observer, for several channels, whose
        // hues a factor doesn't mend, and for a radiometer, which responds alike to all wavelengths
        [[nodiscard]] Float calibrationOf(
            const Float brightness, const Float8& mean, const SpectralContext& context,
            const spectral::SensorResponse* const sensor
        ) noexcept
        {
            if (!sensor || sensor->getChannelCount() != One<ASizeT>() || context.radiometric
                || context.bandwidth < context.range.step())
            {
                return One<Float>();
            }
            const auto seen = context.signal.brightnessOf(spectral::Spectrum{mean});
            return seen > Zero<Float>() ? brightness / seen : One<Float>();
        }
    }

    SpectralContext::SpectralContext(
        const Float heroLambdaIn, const Float bandwidthIn, const spectral::SensorResponse* const sensor
    ) noexcept
        : range(sensor ? sensor->getRange() : spectral::WavelengthRange()),
          wavelengths(spectral::wavelengthsAt(heroLambdaIn, range)), upsampling(spectral::upsamplingAt(wavelengths)),
          signal(
              sensor ? sensor->signalAt(wavelengths)
                     : spectral::SignalContext::ofObserver(spectral::makeXYZContext(heroLambdaIn))
          ),
          ambient(spectral::Spectrum::zero()), heroLambda(heroLambdaIn), bandwidth(bandwidthIn),
          clampWeights(spectral::Spectrum{One<Float8>()}), lineConcentration(One<Float>()),
          visibility(visibilityOf(sensor, wavelengths)),
          nearInfraredShare(range.isVisible() ? Zero<Float8>() : spectral::nearInfraredShare(wavelengths)),
          ultravioletShare(range.isVisible() ? Zero<Float8>() : spectral::ultravioletShare(wavelengths))
    {
        radiometric = sensor && sensor == radiometer().get();
        // (a sensor may see none of them)
        const auto most = spectral::spectralMax(visibility);
        visibility = most > Zero<Float>() ? visibility / Float8(most) : One<Float8>();
    }

    Float SpectralContext::visibleMax(const spectral::SpectralVector& spectrum) const noexcept
    {
        return spectral::spectralMax(spectrum * visibility);
    }

    SpectralContext::SpectralContext(
        const Float heroLambdaIn, const RGBS& ambientLight, const std::vector<std::unique_ptr<LightInfo>>& lights,
        const Float bandwidthIn, const std::vector<std::shared_ptr<const spectral::CumulativeSpectrum>>& colorSpectraIn,
        const std::vector<Float>& colorLightLuminances, const spectral::SensorResponse* const sensor
    )
        : SpectralContext(heroLambdaIn, bandwidthIn, sensor)
    {
        ambient = fromRGB(ambientLight.value);
        // white light of luminance 1, and how far the banded lights exceed it per their luminance
        const auto white = fromRGB(One<RGBS>().value);
        auto excess = One<Float8>();
        const auto step = range.step();
        colorSpectra.reserve(colorSpectraIn.size());
        for (auto index = Zero<ASizeT>(); index < colorSpectraIn.size(); ++index)
        {
            const auto& spectrum = *colorSpectraIn[index];
            auto mean = spectrum.meanAt(wavelengths, bandwidth, range);
            // light, as the banded lights below (one that isn't visible is a sensor's alone)
            const auto luminance = index < colorLightLuminances.size() ? colorLightLuminances[index] : Zero<Float>();
            const auto isLight = luminance > Zero<Float>() || (sensor && luminance < Zero<Float>());
            const auto brightness = isLight ? brightnessTo(sensor, &spectrum) : Zero<Float>();
            if (isLight)
            {
                mean *= Float8(calibrationOf(brightness, mean, *this, sensor));
            }
            colorSpectra.push_back(spectral::Spectrum{mean});
            if (isLight)
            {
                excess = max(excess, excessOf(mean, white.data, brightness, luminance, sensor));
                const auto wide = spectral::spectralMax(spectrum.meanAt(wavelengths, step, range));
                if (bandwidth < step && wide > Zero<Float>())
                {
                    lineConcentration = std::max(lineConcentration, spectral::spectralMax(mean) / wide);
                }
            }
        }
        lightEmittance.reserve(lights.size());
        for (const auto& light : lights)
        {
            auto emittance = emittanceOf(*light);
            const auto isBanded = light->kind == EmitterKind::Banded && light->intensity > Zero<Float>();
            const auto brightness = isBanded ? brightnessTo(sensor, light->bands.get()) : Zero<Float>();
            if (sensor && isBanded && light->bands)
            {
                const auto mean = light->bands->meanAt(wavelengths, bandwidth, range);
                emittance = emittance * calibrationOf(brightness, mean, *this, sensor);
            }
            lightEmittance.push_back(emittance);
            if (isBanded)
            {
                // (a sensor's brightness is that of the bands themselves, of intensity 1)
                excess = max(
                    excess,
                    excessOf(
                        sensor ? emittance.data / Float8(light->intensity) : emittance.data, white.data,
                        brightness, light->intensity, sensor
                    )
                );
                const auto wide = spectral::spectralMax(sampleEmitter(*light, wavelengths, step, range));
                if (bandwidth < step && wide > Zero<Float>())
                {
                    lineConcentration = std::max(
                        lineConcentration,
                        spectral::spectralMax(sampleEmitter(*light, wavelengths, bandwidth, range)) / wide
                    );
                }
            }
            const auto shown = light->angularSolidAngle() * light->discShown;
            if (light->showsDisc && light->isDirectional() && shown > Zero<Float>())
            {
                auto disc = Disc{
                    light->direction, chordSquaredOf(*light), emittance * (One<Float>() / shown),
                    light->discDistance
                };
                if (light->limbDarkened)
                {
                    const auto sine = light->angularRadiusSine();
                    disc.inverseSineSquared = One<Float>() / (sine * sine);
                    disc.darkening = sky::HosekWilkieSky::limbDarkening(wavelengths, light->angularRadius());
                }
                discs.push_back(disc);
            }
        }
        clampWeights = spectral::Spectrum{One<Float8>() / excess};
        pointLights = PointLightLanes(lights, lightEmittance);
        pointLightTree = PointLightTree(lights, pointLights, lightEmittance);
    }

    spectral::Spectrum SpectralContext::emittanceOf(const LightInfo& light) const noexcept
    {
        auto emittance = sampleEmitter(light, wavelengths, bandwidth, range);
        if (radiometric)
        {
            emittance = emittance * light.infrared;
        }
        if (light.gelSpectrum)
        {
            // a measured gel lets its transmittance pass, over the tents as the light's spectrum
            return emittance * light.gelSpectrum->meanAt(wavelengths, bandwidth, range);
        }
        // a gel lets its reflectance spectrum pass
        return light.hasGel() ? emittance * reflectanceFromRGB(light.gel).data : emittance;
    }

    spectral::Spectrum SpectralContext::colorSpectrum(const UInt_32 index) const noexcept
    {
        return index < colorSpectra.size() ? colorSpectra[index] : spectral::Spectrum{One<Float8>()};
    }

    spectral::Spectrum SpectralContext::hullReflectanceOf(const SpotLightGeometry& spot) const noexcept
    {
        // a branch: most reflectors are RGB
        if (spot.hullSpectrum)
        {
            return spectral::Spectrum{
                clamp(spot.hullSpectrum->meanAt(wavelengths, bandwidth, range), Zero<Float8>(), One<Float8>())
            };
        }
        return reflectanceFromRGB(spot.hullReflectance);
    }

    Float SpectralContext::chordSquaredOf(const LightInfo& light) noexcept
    {
        // the cone's solid angle is 4 pi sin^2 of half its angular radius
        return light.angularSolidAngle() / Pi<Float>();
    }

    namespace
    {
        // A sun's radiance where a unit direction meets its disc: the mean times the limb darkening there
        [[nodiscard]] spectral::Spectrum
        darkenedRadiance(const SpectralContext::Disc& disc, const Float4& chordSquared) noexcept
        {
            // the sine of the angle from the disc's middle by the chord c between the two directions, sin^2 = c^2 (1 -
            // c^2 / 4). Over the angular radius's it is where on the disc the direction lies, and the cosine at the
            // sun's surface is mu = sqrt(1 - that^2), for a sun at any distance. (the lanes are the same)
            const auto sineSquared =
                chordSquared * (One<Float4>() - Float4(static_cast<Float>(0.25)) * chordSquared);
            const auto mu = sqrt(
                max(One<Float4>() - sineSquared * Float4(disc.inverseSineSquared), Zero<Float4>())
            );
            const auto cosine = spectral::SpectralVector(x(mu));
            auto darkening = disc.darkening[5];
            for (auto k = static_cast<ASizeT>(5); k > Zero<ASizeT>(); --k)
            {
                darkening = darkening * cosine + disc.darkening[k - One<ASizeT>()];
            }
            return disc.radiance * max(darkening, Zero<spectral::SpectralVector>());
        }
    }

    std::pair<spectral::Spectrum, Float> SpectralContext::discRadiance(const Float4& direction) const noexcept
    {
        auto radiance = spectral::Spectrum{Zero<spectral::SpectralVector>()};
        auto distance = std::numeric_limits<Float>::infinity();
        for (const auto& disc : discs)
        {
            const auto chord = direction - disc.direction;
            const auto chordSquared = dot3v(chord, chord);
            if (x(chordSquared) <= disc.chordSquared && disc.distance <= distance)
            {
                // (a branch: hardly a ray meets a disc, and not every disc is a sun's)
                const auto own =
                    disc.inverseSineSquared > Zero<Float>() ? darkenedRadiance(disc, chordSquared) : disc.radiance;
                // (a nearer one hides those before)
                radiance = disc.distance < distance ? own : radiance + own;
                distance = disc.distance;
            }
        }
        return {radiance, distance};
    }

    spectral::Spectrum SpectralContext::fromRGB(const Float4& rgb) const noexcept
    {
        return spectral::Spectrum{spectral::rgbToIlluminant(rgb, upsampling)};
    }

    namespace
    {
        // The colour that white light has after the reference distance of RGB absorption lengths (as RGB), and that
        // distance
        [[nodiscard]] SpectralContext::AbsorptionColour transmittanceAfter(const Float4& rgb) noexcept
        {
            const auto lengths = max(zeroW(rgb), Zero<Float4>());
            if (allTrue(lengths == Zero<Float4>()))
            {
                return SpectralContext::AbsorptionColour{Zero<Float4>(), One<Float>(), true};
            }
            const auto finite = lengths < Float4(std::numeric_limits<Float>::infinity());
            const auto largest = x(maxv(select(finite, lengths, Zero<Float4>())));
            // (nothing but opaque and clear channels: any distance tells them apart)
            const auto given = w(rgb) > Zero<Float>() ? w(rgb) : largest;
            const auto reference =
                given > Zero<Float>() && given < std::numeric_limits<Float>::infinity() ? given : One<Float>();
            // exp(-reference / length): 0 for a length of 0, 1 for an infinite one
            const auto passing = lengths > Zero<Float4>();
            const auto transmittance = select(
                passing, exp(-Float4(reference) / select(passing, lengths, One<Float4>())), Zero<Float4>()
            );
            return SpectralContext::AbsorptionColour{zeroW(transmittance), reference, false};
        }
    }

    spectral::Spectrum SpectralContext::absorptionLengthsFromRGB(const Float4& rgb) const noexcept
    {
        const auto after = transmittanceAfter(rgb);
        // most surfaces are opaque: nothing to upsample
        if (after.opaque)
        {
            return spectral::Spectrum::zero();
        }
        // as a reflectance: white passes all the light at every wavelength, a grey its share
        return absorptionLengthsOf(
            spectral::Spectrum{spectral::rgbToReflectance(after.colour, upsampling)}, after.reference
        );
    }

    SpectralContext::AbsorptionColour SpectralContext::absorptionColourOf(const Float4& rgb) noexcept
    {
        auto after = transmittanceAfter(rgb);
        if (!after.opaque)
        {
            after.colour = spectral::reflectanceColour(after.colour);
        }
        return after;
    }

    spectral::Spectrum SpectralContext::absorptionLengthsOfColour(const AbsorptionColour& absorption) const noexcept
    {
        if (absorption.opaque)
        {
            return spectral::Spectrum::zero();
        }
        return absorptionLengthsOf(
            spectral::Spectrum{spectral::colourSpectrum(absorption.colour, upsampling)}, absorption.reference
        );
    }

    spectral::Spectrum SpectralContext::absorptionLengthsOf(
        const spectral::Spectrum& transmittance, const Float reference
    ) const noexcept
    {
        const auto spectrum = clamp(transmittance.data, Zero<Float8>(), One<Float8>());
        // a wavelength that nothing passes is opaque (0, as an opaque surface's channel is), one that all the light
        // passes has no logarithm to divide by
        const auto absorbed = spectrum < One<Float8>();
        const auto some = spectrum > Zero<Float8>();
        const auto divisor = select(absorbed & some, log(select(some, spectrum, One<Float8>())), NegativeOne<Float8>());
        return spectral::Spectrum{select(
            some, select(absorbed, Float8(-reference) / divisor, Float8(std::numeric_limits<Float>::infinity())),
            Zero<Float8>()
        )};
    }

    spectral::Spectrum SpectralContext::meanFreePathsFromRGB(const Float4& rgb) const noexcept
    {
        return spectral::Spectrum{spectral::rgbToUnbounded(rgb, upsampling)};
    }

    spectral::Spectrum SpectralContext::reflectanceFromRGB(const Float4& rgb) const noexcept
    {
        return spectral::Spectrum{spectral::rgbToReflectance(rgb, upsampling)};
    }

    spectral::Spectrum SpectralContext::fromColour(const Float4& colour) const noexcept
    {
        return spectral::Spectrum{spectral::colourSpectrum(colour, upsampling)};
    }

    spectral::Spectrum SpectralContext::lightFromColour(const Float4& colour) const noexcept
    {
        return spectral::Spectrum{spectral::colourSpectrum(colour, upsampling) * upsampling.illuminant};
    }
}
