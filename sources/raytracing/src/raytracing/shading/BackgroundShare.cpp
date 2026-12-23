#include "raytracing/shading/BackgroundShare.h"
#include "../../stdafx.h"

#include "raytracing/shading/SceneShader.h"
#include "raytracing/shading/shaders/EnvironmentLight.h"

namespace raytracer
{
    BackgroundShare::BackgroundShare(
        const SceneShader& scene, const Float4& point, const Float4& normal, const ASizeT lightSamples,
        const ASizeT rays
    ) noexcept
        : environment(scene.environment()), lightSamples(lightSamples), rays(rays), rayDensity(Zero<Float>()),
          direction(Zero<Float4>()),
          portals(
              environment && lightSamples > Zero<ASizeT>() && !scene.getEnvironmentPortals().empty()
                  ? PortalView(scene.getEnvironmentPortals(), point, normal)
                  : PortalView()
          )
    {
    }

    Float BackgroundShare::weight() const noexcept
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
}
