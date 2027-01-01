#include "raytracing/shading/Raytrace.h"
#include "../../stdafx.h"

#include "raytracing/shading/RayMedia.h"

namespace raytracer
{
    Raytrace::Raytrace() noexcept
        : originIntersection(), traceDepth(), visibilityIndex(), importance(), spectralContext(), seed(), strataSeed(),
          stratum(), glossy(), diffuseBounce(), heatBounce(), causticPath(), bent(), weighsEmitters(), features(), fog(),
          passIndex(), lanes(AllLanes), lightShare(), media()
    {
    }

    Raytrace::Raytrace(
        const RayCast& rayCast, const SceneIntersection* const originIntersection, const ASizeT traceDepth,
        const Float visibilityIndex, const SpectralContext* const spectralContext, const UInt_32 seed
    ) noexcept
        : rayCast(rayCast), originIntersection(originIntersection), traceDepth(traceDepth),
          visibilityIndex(visibilityIndex), importance(visibilityIndex), spectralContext(spectralContext), seed(seed),
          strataSeed(seed), stratum(),
          glossy(), diffuseBounce(), heatBounce(), causticPath(), bent(), weighsEmitters(), features(), fog(), passIndex(),
          lanes(AllLanes), lightShare(), media()
    {
    }

    void Raytrace::inMedia(const RayMedia* const inside) noexcept
    {
        media = inside && !inside->empty() ? inside : nullptr;
        rayCast.insideIds = media ? media->ids() : nullptr;
    }

    void Raytrace::within(const Raytrace& incident) noexcept
    {
        media = incident.media;
        rayCast.insideIds = incident.rayCast.insideIds;
    }
}
