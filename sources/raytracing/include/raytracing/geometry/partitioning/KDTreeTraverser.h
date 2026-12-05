#pragma once

#include "GeometryNodesTraverser.h"
#include "KDTreeRoot.h"

namespace raytracer {
  using namespace primitives;

  template <typename IntersectionInfoType>
  class KDTreeTraverser {
  public:
    virtual ~KDTreeTraverser() = default;

    [[nodiscard]] virtual Float findNearestIntersection(
        const GeometryNodesTraverser<IntersectionInfoType> &geometryNodesTraverser, const KDTreeRoot &root,
        const RayCast &rayCast, const IntersectionInfoType *const originIntersection,
        IntersectionInfoType &intersectionOut
    ) const noexcept = 0;

    [[nodiscard]] virtual Float findAnyIntersection(
        const GeometryNodesTraverser<IntersectionInfoType> &geometryNodesTraverser, const KDTreeRoot &root,
        const RayCast &rayCast, const IntersectionInfoType *const originIntersection,
        IntersectionInfoType &intersectionOut
    ) const noexcept = 0;
  };
}
