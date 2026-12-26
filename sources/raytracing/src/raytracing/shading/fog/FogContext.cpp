#include "raytracing/shading/fog/FogContext.h"
#include "../../../stdafx.h"

#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/fog/Fog.h"

namespace raytracer
{
    FogContext::FogContext(
        const Fog& fog, const SpectralContext& context, const SpectralContext& reference,
        const std::vector<std::unique_ptr<LightInfo>>& sceneLights, const Float environmentFluence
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
        for (auto index = Zero<ASizeT>(); index < sceneLights.size(); ++index)
        {
            FogLight::add(
                *sceneLights[index], index, context.lightEmittance[index], reference.emittanceOf(*sceneLights[index]),
                lights
            );
        }
        if (environmentFluence > Zero<Float>())
        {
            // the same from everywhere, from no direction: scattered as if evenly
            FogLight light;
            light.index = sceneLights.size();
            light.environment = true;
            light.distant = true;
            const auto white = zeroW(One<Float4>());
            light.power = environmentFluence * horizontalSum(context.fromRGB(white).data);
            light.brightness = environmentFluence * horizontalSum(reference.fromRGB(white).data);
            lights.push_back(light);
        }
    }
}
