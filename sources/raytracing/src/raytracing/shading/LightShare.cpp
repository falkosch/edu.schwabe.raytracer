#include "raytracing/shading/LightShare.h"
#include "../../stdafx.h"

#include "raytracing/geometry/SceneIntersection.h"
#include "raytracing/shading/Raytrace.h"
#include "raytracing/shading/shaders/EnvironmentLight.h"

namespace raytracer
{
    LightShare::LightShare(
        const SceneShader& scene, const Float4& point, const Float4& normal, const ASizeT lightSamples,
        const ASizeT rays
    ) noexcept
        : environment(scene.environment()), lightSamples(lightSamples), rays(rays), rayDensity(Zero<Float>()),
          direction(Zero<Float4>()),
          portals(
              environment && lightSamples > Zero<ASizeT>() && !scene.getEnvironmentPortals().empty()
                  ? PortalView(scene.getEnvironmentPortals(), point, normal)
                  : PortalView()
          ),
          scene(&scene), incidentRay(), intersection(), lightCutoff(Zero<Float4>()), emitterSamples(),
          emitterSampler()
    {
    }

    void LightShare::weighEmitters(
        const Raytrace& incidentRayIn, const SceneIntersection& intersectionIn, const Float4& lightCutoffIn,
        const ASizeT emitterSamplesIn, std::optional<SceneShader::LightPointSampler>& emitterSamplerIn
    ) noexcept
    {
        incidentRay = &incidentRayIn;
        intersection = &intersectionIn;
        lightCutoff = lightCutoffIn;
        emitterSamples = emitterSamplesIn;
        emitterSampler = &emitterSamplerIn;
    }

    Float LightShare::backgroundWeight() const noexcept
    {
        if (!environment || lightSamples == Zero<ASizeT>())
        {
            return One<Float>();
        }
        auto density = environment->density(direction);
        // a branch: few scenes have portals
        if (const auto share = portals.share(); share > Zero<Float>())
        {
            density = share * portals.density(direction) + (One<Float>() - share) * density;
        }
        return One<Float>() - SceneShader::environmentWeight(lightSamples, density, rays, rayDensity);
    }

    Float LightShare::emitterWeight(
        const LightInfo& light, const Float4& point, const bool beyondShadowRays
    ) const noexcept
    {
        if (!emitterSampler)
        {
            return Zero<Float>();
        }
        if (beyondShadowRays)
        {
            return One<Float>();
        }
        if (!*emitterSampler || (*emitterSampler)->light != &light)
        {
            emitterSampler->emplace(scene->lightPointSampler(light, *incidentRay, lightCutoff, *intersection));
        }
        const auto found = SceneShader::lightPointDensity(**emitterSampler, point - intersection->vertex);
        if (!found.emits)
        {
            return Zero<Float>();
        }
        return powerHeuristic(
            static_cast<Float>(rays), rayDensity, static_cast<Float>(emitterSamples), found.pdf
        );
    }
}
