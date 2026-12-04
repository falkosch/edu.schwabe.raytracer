#pragma once

#include "common/HDRImage.h"
#include "common/PassIndexMap.h"
#include "common/StatisticsCookie.h"

#include <memory>

namespace raytracer
{
  /*
   * Struct for the raytrace output
   */
  struct RaytraceOutput
  {
    std::shared_ptr<HDRImage> image, timingMap, depthMap;

    // The objects the pixels' primary rays hit first, by their pass indices (SceneObject::getPassIndex)
    std::shared_ptr<PassIndexMap> passIndexMap;

    bool state;

    Float_64 durationSeconds;

    StatisticsCookie statistics;

    RaytraceOutput() noexcept;
  };
}
