#pragma once

#include <vectorization.h>

namespace raytracer {
  using namespace vectorization;

  template <typename RayType, typename IntersectionType>
  struct Intersectable {
    virtual ~Intersectable() = default;

    [[nodiscard]] virtual Float findNearestIntersection(
        const RayType &ray, const IntersectionType *originIntersection, IntersectionType &intersectionOut
    ) const noexcept = 0;

    [[nodiscard]] virtual Float findAnyIntersection(
        const RayType &ray, const IntersectionType *originIntersection, IntersectionType &intersectionOut
    ) const noexcept = 0;
  };
}
