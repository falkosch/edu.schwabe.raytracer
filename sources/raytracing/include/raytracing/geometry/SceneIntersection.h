#pragma once

#include "FacetIntersection.h"
#include "ObjectGeometry.h"

namespace raytracer {
  using namespace vectorization;

  /*
   * Struct for the handling of scene intersections
   */
  struct SceneIntersection : FacetIntersection {
    Float4 smoothedNdotI;

    Float4 reflectedDirection;

    const ObjectGeometry *object;

    SceneIntersection() noexcept;

    // Sets smoothedNdotI and reflectedDirection for a ray of the direction, by the smoothed normal
    void reflectAlong(const Float4 &direction) noexcept;
  };
}
