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

    // Sets smoothedNdotI and reflectedDirection for a ray of the direction, by the smoothed normal. At the outline of
    // a coarse mesh that may face away from the ray although the facet faces it: then it turns to just face it too
    // (facingAs), or the hit would count as one from inside the object, without light
    void reflectAlong(const Float4 &direction) noexcept;

    // The normal (a unit vector) where it faces a ray of the direction as the surface does, else turned to just so
    [[nodiscard]] Float4 facingAs(const Float4 &normal, const Float4 &direction) const noexcept;

    // Takes another normal than the surface's (a normal channel's, a unit vector) as the smoothed one, for a ray of the
    // direction, and turns the reflection with it. A normal that would mirror the ray below the smooth surface mirrors
    // it along the surface instead: the ray couldn't see that side of a bump, and a normal that points away from it
    // would tell of the surface's other side
    void bend(const Float4 &normal, const Float4 &direction) noexcept;
  };
}
