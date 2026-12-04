#include "raytracing/shading/RaytraceBaseParameters.h"
#include "../../stdafx.h"

namespace raytracer
{
    RaytraceBaseParameters::RaytraceBaseParameters() noexcept
        : visibilityCutoff(), maxDistance(), maxTraceDepth(), sceneShader(), cullingOrientation(), glossySamples(16),
          sphereLightSamples(16), diffuseSamples(), manyLightSamples(), seedOffset(), glossyClamp(),
          regularizePaths(), logPassLoad(), adaptiveRounds(), adaptiveThreshold(), denoise(), irradianceCaching()
    {
    }
}