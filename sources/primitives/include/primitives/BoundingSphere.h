#pragma once

#include "AxisAlignedBoundingBox.h"

namespace primitives {
  using namespace vectorization;

  struct [[nodiscard]] BoundingSphere {
    // contains the XYZ-coords of the sphere's center and the radius as the w-component
    Float4 centerRadius;

    BoundingSphere() noexcept;
    explicit BoundingSphere(const Float4 &center, Float radius) noexcept;
  };

  AxisAlignedBoundingBox bounding(const BoundingSphere &sphere) noexcept;

  [[nodiscard]] bool overlaps(const RayCast &rayCast, const BoundingSphere &sphere) noexcept;

  [[nodiscard]] Float
  nearestIntersection(const RayCast &rayCast, const BoundingSphere &sphere, Size2::ValueType originId) noexcept;

  // The distances along the ray's line (its direction of length 1) where it enters (x and z) and leaves (y and w) the
  // sphere, the span a CSG operand has: negative infinity in all lanes where it misses or the sphere lies behind its
  // start
  Float4 crossings(const Ray &ray, const BoundingSphere &sphere) noexcept;

  // The signed distance of a point (its w ignored) from the sphere's surface, negative inside: exact
  // (https://iquilezles.org/articles/distfunctions/, sphere)
  [[nodiscard]] Float signedDistance(const BoundingSphere &sphere, const Float4 &point) noexcept;
}
