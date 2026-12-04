#include "raytracing/shading/SpectralContext.h"
#include "../../stdafx.h"

#include "raytracing/shading/EmitterSPD.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/spectral/wavelengths.h"

namespace raytracer
{
    SpectralContext::SpectralContext(const Float heroLambdaIn) noexcept
        : heroLambda(heroLambdaIn), wavelengths(spectral::wavelengthsAt(heroLambdaIn)),
          smitsBasis(spectral::smitsBasisAt(wavelengths)), xyz(spectral::makeXYZContext(heroLambdaIn)),
          ambient(spectral::Spectrum::zero()), lightEmittance(), pointLights()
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
        }
        pointLights = PointLightLanes(lights, lightEmittance);
    }

    spectral::Spectrum SpectralContext::fromRGB(const Float4& rgb) const noexcept
    {
        return spectral::Spectrum{spectral::rgbToIlluminant(rgb, smitsBasis)};
    }

    spectral::Spectrum SpectralContext::absorptionLengthsFromRGB(const Float4& rgb) const noexcept
    {
        return spectral::Spectrum{spectral::rgbToSpectrum(rgb, smitsBasis)};
    }

    spectral::Spectrum SpectralContext::reflectanceFromRGB(const Float4& rgb) const noexcept
    {
        return spectral::Spectrum{spectral::rgbToReflectance(rgb, smitsBasis)};
    }
}
