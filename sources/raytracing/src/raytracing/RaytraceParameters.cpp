#include "raytracing/RaytraceParameters.h"
#include "../stdafx.h"

namespace raytracer
{
    RaytraceParameters::RaytraceParameters() noexcept
        : perspectiveFOV(), samplingFactor(), superSamplingFactor(), tileSize(), cancellable(), centerFirst(), keepIrradianceRecords(),
          observer(), camera()
    {
    }
}