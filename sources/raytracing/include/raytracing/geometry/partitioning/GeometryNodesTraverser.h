#pragma once

#include "GeometryNode.h"

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  template <typename IntersectionInfoType>
  class GeometryNodesTraverser {
  public:
    virtual ~GeometryNodesTraverser() = default;

    // Finds the nearest intersection of a Ray within a geometry.
    [[nodiscard]] virtual Float findNearestIntersection(
        GeometryNodeSpan geometryNodes, const RayCast &rayCast, const IntersectionInfoType *originIntersection,
        IntersectionInfoType &intersectionOut
    ) const noexcept = 0;

    // Finds any intersection of a Ray within a geometry.
    [[nodiscard]] virtual Float findAnyIntersection(
        GeometryNodeSpan geometryNodes, const RayCast &rayCast, const IntersectionInfoType *originIntersection,
        IntersectionInfoType &intersectionOut
    ) const noexcept = 0;
  };
}
