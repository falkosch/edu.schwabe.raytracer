#include "raytracing/shading/fog/FogContext.h"
#include "../../../stdafx.h"

#include "raytracing/shading/EnvironmentPortals.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/fog/Fog.h"
#include "raytracing/shading/fog/UnsampledFogLights.h"

#include <shading/henyey_greenstein.h>

#include <algorithm>
#include <utility>

namespace raytracer
{
    namespace
    {
        // The light in the context, and its spectrum per its brightness (FogLightLanes::spectrumOf); none for a dark
        // one
        void addUnsampled(
            const UnsampledFogLight& unsampled, const spectral::Spectrum& emittance,
            const spectral::Spectrum& reference, const SpectralContext& context, std::vector<FogLight>& lights,
            FogLightLanes::Spectra& spectra
        )
        {
            auto light = unsampled.light;
            const auto unit = light.power;
            light.power = unit * horizontalSum(emittance.data);
            light.brightness = unit * horizontalSum(reference.data);
            if (!(light.brightness > Zero<Float>()))
            {
                return;
            }
            const auto peak = max3(unsampled.share);
            auto spectrum = emittance.data * spectral::SpectralVector(peak * unit / light.brightness);
            // (a branch: few lights have a colour of their own beside their emittance's)
            if (!allTrue3(unsampled.share == xxxx(unsampled.share)))
            {
                spectrum *= context.reflectanceFromRGB(unsampled.share / Float4(peak)).data;
            }
            lights.push_back(light);
            spectra.push_back(spectrum);
        }

        // Those that are estimated first, then those that are guessed where they are faint
        void sortUnsampled(std::vector<FogLight>& lights, FogLightLanes::Spectra& spectra)
        {
            std::vector<FogLight> sortedLights;
            FogLightLanes::Spectra sortedSpectra;
            sortedLights.reserve(lights.size());
            sortedSpectra.reserve(lights.size());
            const auto kindOf = [](const FogLight& light)
            {
                return light.isEstimated() ? 0 : light.isGuessed() ? 1 : 2;
            };
            for (const auto kind : {0, 1, 2})
            {
                for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
                {
                    if (kindOf(lights[index]) == kind)
                    {
                        sortedLights.push_back(lights[index]);
                        sortedSpectra.push_back(spectra[index]);
                    }
                }
            }
            lights = std::move(sortedLights);
            spectra = std::move(sortedSpectra);
        }
    }

    FogContext::FogContext(
        const Fog& fog, const SpectralContext& context, const SpectralContext& reference,
        const std::vector<std::unique_ptr<LightInfo>>& sceneLights,
        const std::vector<std::shared_ptr<const LightInfo>>& sceneGlows, const Float environmentFluence,
        const EnvironmentPortals& portals, const UnsampledFogLights* const unsampled
    )
        : ambientBrightness(horizontalSum(reference.ambient.data))
    {
        albedos.reserve(fog.count());
        meanAlbedos.reserve(fog.count());
        for (auto index = Zero<ASizeT>(); index < fog.count(); ++index)
        {
            const auto& volume = fog.volume(index);
            const auto albedoAt = [&volume](const SpectralContext& wavelengths)
            {
                return volume.albedoSpectrum == FogVolume::NoSpectrum
                    ? wavelengths.reflectanceFromRGB(volume.albedo).data
                    : clamp(wavelengths.colorSpectrum(volume.albedoSpectrum).data, Zero<Float8>(), One<Float8>());
            };
            albedos.push_back(spectral::Spectrum{albedoAt(context)});
            meanAlbedos.push_back(horizontalSum(albedoAt(reference)) / static_cast<Float>(Float8::SIZE));
        }
        std::vector<FogLight> lit;
        FogLightLanes::Spectra spectra;
        if (unsampled)
        {
            for (const auto& light : unsampled->lights)
            {
                const auto index = light.light.index;
                addUnsampled(
                    light, context.lightEmittance[index], reference.emittanceOf(*sceneLights[index]), context, lit,
                    spectra
                );
            }
        }
        for (auto index = Zero<ASizeT>(); !unsampled && index < sceneLights.size(); ++index)
        {
            FogLight::add(
                *sceneLights[index], index, context.lightEmittance[index], reference.emittanceOf(*sceneLights[index]),
                lit
            );
        }
        if (!portals.empty())
        {
            for (auto& light : lit)
            {
                light.portals = light.distant ? &portals : nullptr;
            }
        }
        if (environmentFluence > Zero<Float>())
        {
            // the same from everywhere, from no direction: scattered as if evenly
            FogLight light;
            light.index = sceneLights.size();
            light.environment = true;
            light.distant = true;
            light.portals = portals.empty() ? nullptr : &portals;
            const auto white = zeroW(One<Float4>());
            light.power = environmentFluence * horizontalSum(context.fromRGB(white).data);
            light.brightness = environmentFluence * horizontalSum(reference.fromRGB(white).data);
            lit.push_back(light);
        }
        // the cosines of 8 directions towards a light that a ray passes, even over the half turn (its light along the
        // ray is even in the angle)
        const Float8 cosines{
            static_cast<Float>(-0.98078528), static_cast<Float>(-0.83146961), static_cast<Float>(-0.55557023),
            static_cast<Float>(-0.19509032), static_cast<Float>(0.19509032), static_cast<Float>(0.55557023),
            static_cast<Float>(0.83146961), static_cast<Float>(0.98078528)
        };
        auto scattering = Zero<Float>();
        auto evenShare = One<Float>();
        for (auto index = Zero<ASizeT>(); index < fog.count(); ++index)
        {
            const auto anisotropy = vectorization::abs(fog.volume(index).anisotropy);
            const auto peak = x1(henyeyGreenstein(One<Float8>(), Float8(anisotropy)));
            if (meanAlbedos[index] * peak > scattering)
            {
                scattering = meanAlbedos[index] * peak;
                evenShare = horizontalSum(henyeyGreenstein(cosines, Float8(anisotropy)))
                    / (static_cast<Float>(Float8::SIZE) * peak);
            }
        }
        if (unsampled)
        {
            // (the environment's light is taken at a point of the ray)
            spectra.resize(lit.size());
            sortUnsampled(lit, spectra);
        }
        lights = FogLightLanes(std::move(lit), scattering, evenShare, std::move(spectra));
        if (sceneGlows.empty())
        {
            return;
        }
        std::vector<FogLight> glowing;
        glowEmittance.reserve(sceneGlows.size());
        for (auto index = Zero<ASizeT>(); index < sceneGlows.size(); ++index)
        {
            glowEmittance.push_back(context.emittanceOf(*sceneGlows[index]));
            if (!unsampled)
            {
                FogLight::add(
                    *sceneGlows[index], sceneLights.size() + One<ASizeT>() + index, glowEmittance.back(),
                    reference.emittanceOf(*sceneGlows[index]), glowing
                );
            }
        }
        FogLightLanes::Spectra glowSpectra;
        if (unsampled)
        {
            for (const auto& glow : unsampled->glows)
            {
                const auto index = glow.light.index - sceneLights.size() - One<ASizeT>();
                addUnsampled(
                    glow, glowEmittance[index], reference.emittanceOf(*sceneGlows[index]), context, glowing, glowSpectra
                );
            }
            sortUnsampled(glowing, glowSpectra);
        }
        glows = FogLightLanes(std::move(glowing), scattering, evenShare, std::move(glowSpectra));
    }
}
