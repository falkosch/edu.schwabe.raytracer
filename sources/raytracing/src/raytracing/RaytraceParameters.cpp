#include "raytracing/RaytraceParameters.h"
#include "../stdafx.h"

namespace raytracer
{
    RaytraceParameters::RaytraceParameters()
        : RaytraceBaseParameters(), resolution(), perspectiveZPlanes(), perspectiveFOV(), samplingFactor(),
          superSamplingFactor(), tileSize(), cancellable(), centerFirst(), observer(), camera()
    {
    }
}