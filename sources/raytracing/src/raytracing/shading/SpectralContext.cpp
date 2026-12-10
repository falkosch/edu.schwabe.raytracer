#include "raytracing/shading/SpectralContext.h"
#include "../../stdafx.h"

#include "raytracing/shading/EmitterSPD.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/spectral/wavelengths.h"

namespace raytracer
{
    SpectralContext::SpectralContext(const Float heroLambdaIn) noexcept
        : wavelengths(spectral::wavelengthsAt(heroLambdaIn)), smitsBasis(spectral::smitsBasisAt(wavelengths)),
          xyz(spectral::makeXYZContext(heroLambdaIn)), ambient(spectral::Spectrum::zero()), heroLambda(heroLambdaIn)
    {
    }

    SpectralContext::SpectralContext(
        const Float heroLambdaIn, const RGBS& ambientLight, const std::vector<std::unique_ptr<LightInfo>>& lights
    )
        : SpectralContext(heroLambdaIn)
    {
        ambient = fromRGB(ambientLight.value);
        lightEmittance.reserve(lights.size());
        for (const auto& light : lights)
        {
            auto emittance = sampleEmitter(*light, wavelengths);
            // a spot's gel lets its reflectance spectrum pass
            if (light->isSpot() && light->spot->hasGel())
            {
                emittance = emittance * reflectanceFromRGB(light->spot->gel).data;
            }
            lightEmittance.push_back(emittance);
            if (light->showsDisc && light->isDirectional() && light->angularSolidAngle() > Zero<Float>())
            {
                discs.push_back(Disc{
                    light->direction, light->angularRadiusCosine(), emittance * (One<Float>() / light->angularSolidAngle())
                });
            }
        }
        pointLights = PointLightLanes(lights, lightEmittance);
    }

    spectral::Spectrum SpectralContext::discRadiance(const Float4& direction) const noexcept
    {
        auto radiance = spectral::Spectrum{Zero<spectral::SpectralVector>()};
        for (const auto& disc : discs)
        {
            if (dot3(direction, disc.direction) >= disc.cosine)
            {
                radiance += disc.radiance;
            }
        }
        return radiance;
    }

    spectral::Spectrum SpectralContext::fromRGB(const Float4& rgb) const noexcept
    {
        return spectral::Spectrum{spectral::rgbToIlluminant(rgb, smitsBasis)};
    }

    spectral::Spectrum SpectralContext::absorptionLengthsFromRGB(const Float4& rgb) const noexcept
    {
        const auto lengths = max(zeroW(rgb), Zero<Float4>());
        // most surfaces are opaque: nothing to upsample
        if (allTrue(lengths == Zero<Float4>()))
        {
            return spectral::Spectrum::zero();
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
        // per white's spectrum (Smits' white isn't flat): white passes all the light at every wavelength, a grey its
        // share
        const auto spectrum = clamp(
            spectral::rgbToSpectrum(zeroW(transmittance), smitsBasis)
                / spectral::rgbToSpectrum(zeroW(One<Float4>()), smitsBasis),
            Zero<Float8>(), One<Float8>()
        );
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
        return spectral::Spectrum{spectral::rgbToSpectrum(rgb, smitsBasis)};
    }

    spectral::Spectrum SpectralContext::reflectanceFromRGB(const Float4& rgb) const noexcept
    {
        return spectral::Spectrum{spectral::rgbToReflectance(rgb, smitsBasis)};
    }
}
