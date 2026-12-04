#include "raytracing/RaytraceOutput.h"
#include "../stdafx.h"

namespace raytracer
{
  RaytraceOutput::RaytraceOutput() noexcept
    : image(), timingMap(), depthMap(), passIndexMap(), state(), durationSeconds(), statistics()
  {
  }
}
