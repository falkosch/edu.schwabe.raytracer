#include "raytracing/RaytraceParameters.h"
#include "../stdafx.h"

namespace raytracer
{
    RaytraceParameters::RaytraceParameters() noexcept
        : perspectiveFOV(), samplingFactor(), superSamplingFactor(), tileSize(), cancellable(), cancellableAfter(),
          centerFirst(), keepIrradianceRecords(), spectralOutput(), rawMaps(), observer(), camera()
    {
    }
}