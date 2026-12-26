#include "raytracing/shading/fog/FogContext.h"
#include "../../../stdafx.h"

#include "raytracing/shading/EnvironmentPortals.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/fog/Fog.h"

#include <shading/henyey_greenstein.h>

#include <algorithm>
#include <utility>

namespace raytracer
{
    FogContext::FogContext(
        const Fog& fog, const SpectralContext& context, const SpectralContext& reference,
        const std::vector<std::unique_ptr<LightInfo>>& sceneLights,
        const std::vector<std::shared_ptr<const LightInfo>>& sceneGlows, const Float environmentFluence,
        const EnvironmentPortals& portals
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
        for (auto index = Zero<ASizeT>(); index < sceneLights.size(); ++index)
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
        auto scattering = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < fog.count(); ++index)
        {
            const auto anisotropy = vectorization::abs(fog.volume(index).anisotropy);
            const auto peak = x1(henyeyGreenstein(One<Float8>(), Float8(anisotropy)));
            scattering = std::max(scattering, meanAlbedos[index] * peak);
        }
        lights = FogLightLanes(std::move(lit), scattering);
        if (sceneGlows.empty())
        {
            return;
        }
        std::vector<FogLight> glowing;
        glowEmittance.reserve(sceneGlows.size());
        for (auto index = Zero<ASizeT>(); index < sceneGlows.size(); ++index)
        {
            glowEmittance.push_back(context.emittanceOf(*sceneGlows[index]));
            FogLight::add(
                *sceneGlows[index], sceneLights.size() + One<ASizeT>() + index, glowEmittance.back(),
                reference.emittanceOf(*sceneGlows[index]), glowing
            );
        }
        glows = FogLightLanes(std::move(glowing), scattering);
    }
}
