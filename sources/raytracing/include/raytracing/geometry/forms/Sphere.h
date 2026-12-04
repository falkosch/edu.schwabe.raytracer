#pragma once

#include "Form.h"

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  struct Sphere : Form {
    BoundingSphere bounding;

    Sphere() noexcept;
    explicit Sphere(const BoundingSphere &bounding) noexcept;
    explicit Sphere(const Float4 &center, Float radius) noexcept;

    ~Sphere() override;

    AxisAlignedBoundingBox getBounding() const noexcept override;

    [[nodiscard]] Float findNearestIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float findAnyIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override {
      return static_cast<Float>(17.625846);
    }
  };
}
