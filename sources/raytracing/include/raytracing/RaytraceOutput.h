#pragma once

#include "common/HDRImage.h"
#include "common/PassIndexMap.h"
#include "common/SpectralImage.h"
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

    // The objects the pixels' primary rays hit first, by their pass indices (ObjectGeometry::getPassIndex)
    std::shared_ptr<PassIndexMap> passIndexMap;

    // The image's spectral radiance in 8 bins per pixel, where the parameters asked for it
    // (RaytraceParameters::spectralOutput), denoised as the image is; null otherwise
    std::shared_ptr<SpectralImage> spectralImage;

    bool state;

    Float_64 durationSeconds;

    StatisticsCookie statistics;

    RaytraceOutput() noexcept;
  };
}
