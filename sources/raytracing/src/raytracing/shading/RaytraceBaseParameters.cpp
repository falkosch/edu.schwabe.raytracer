#include "raytracing/shading/RaytraceBaseParameters.h"
#include "../../stdafx.h"

namespace raytracer
{
    RaytraceBaseParameters::RaytraceBaseParameters() noexcept
        : visibilityCutoff(), maxDistance(), maxTraceDepth(), sceneShader(), cullingOrientation(), glossySamples(16),
          areaLightRays(16), warmingLightRays(), areaLightFirstRays(), diffuseSamples(), subsurfaceSamples(),
          dispersionRays(8), fogSamples(8), dofPrimaryRays(1), causticPhotons(), manyLightSamples(), heatBounces(), seedOffset(), glossyClamp(),
          regularizePaths(), logPassLoad(), adaptiveRounds(), adaptiveThreshold(), denoise(), irradianceCaching(),
          textureFiltering()
    {
    }
}