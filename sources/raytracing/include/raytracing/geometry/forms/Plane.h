#pragma once

#include "Form.h"

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  class Plane : public Form {
    void reconstructFacetEdgesFromPlaneEquation(const Float4 &planeEquation) noexcept;

  public:
    SplittingPlane plane;
    FacetEdges baseVectors;

    Plane() noexcept;
    explicit Plane(const Float4 &planeEquation) noexcept;
    explicit Plane(const Float4 &origin, const Float4 &normal) noexcept;
    explicit Plane(const Float4 &origin, const FacetEdges &baseVectors) noexcept;

    ~Plane() override;

    [[nodiscard]] bool isInfinite() const noexcept override;

    [[nodiscard]] std::optional<PlaneReach> planeReach() const noexcept override;

    [[nodiscard]] Float findNearestIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float findAnyIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] bool isSolid() const noexcept override;

    void findSpans(const RayCast &rayCast, SpanList &spansOut) const noexcept override;

    void spanIntersection(
        const RayCast &rayCast, const SpanBound &bound, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] SurfaceDifferentials
    differentialsAt(const RayCast &rayCast, const FacetIntersection &hit) const noexcept override;

    [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override {
      return static_cast<Float>(8.702675);
    }
  };
}
