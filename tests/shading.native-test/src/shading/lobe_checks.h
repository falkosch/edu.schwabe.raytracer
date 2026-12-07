#pragma once

#include "shading_tests.h"

namespace shading::test {
  // Checks, through the interface alone, that the lobe's samples agree with its value and density: at the sampled
  // directions the density is the samples' and the value (times the cosine) their weight times the density, each
  // within the tolerance relative to it, and the cosines its Fresnel reflectance takes are the samples'. Only the
  // lanes that pass `counts` (a direction and its lane's density).
  void assertSamplesMatchTheLobe(
      const Lobe &lobe, Float tolerance, const wchar_t *message, bool (*counts)(const Float4 &direction, Float density)
  );

  // The density's integral over the sphere of directions: midpoints of a grid, even in the cosine to the axis and the
  // angle around it, 8 directions at a time
  [[nodiscard]] Float densityIntegral(const Lobe &lobe, const Float4 &axis);

  // The mean over the lobe's samples of their cosine to the axis
  [[nodiscard]] Float meanSampledCosine(const Lobe &lobe, const Float4 &axis);

  // The value in the first lane
  [[nodiscard]] Float firstLane(const Float8 &values);

  // Any direction with a density
  [[nodiscard]] bool anyDirection(const Float4 &direction, Float density);
}
