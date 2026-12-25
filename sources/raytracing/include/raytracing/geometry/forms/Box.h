#pragma once

#include "BoxTextureMapping.h"
#include "Form.h"

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  struct Box : Form {
    AxisAlignedBoundingBox bounding;
    BoxTextureMapping textureMapping;

    Box() noexcept;
    explicit Box(BoxTextureMapping textureMapping) noexcept;
    explicit Box(const AxisAlignedBoundingBox &bounding) noexcept;
    explicit Box(const Float4 &min, const Float4 &max) noexcept;

    ~Box() override;

    AxisAlignedBoundingBox getBounding() const noexcept override;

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
      return static_cast<Float>(8.885920);
    }
  };
}
