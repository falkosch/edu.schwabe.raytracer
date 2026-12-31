#include "raytracing/geometry/forms/Form.h"
#include "../../../stdafx.h"

namespace raytracer {
  Form::~Form() = default;

  std::optional<Form::PlaneReach> Form::planeReach() const noexcept {
    return {};
  }

  bool Form::isInfinite() const noexcept {
    return false;
  }

  ASizeT Form::getFaceCount() const noexcept {
    return Zero<ASizeT>();
  }

  AxisAlignedBoundingBox Form::getBounding() const noexcept {
    return AxisAlignedBoundingBox(oneW(NegativeOne<Float4>()), One<Float4>());
  }

  AxisAlignedBoundingBox Form::includeInBounding(const AxisAlignedBoundingBox &aabb) const noexcept {
    return extendBy(aabb, getBounding());
  }

  bool Form::overlaps(const AxisAlignedBoundingBox &aabb) const noexcept {
    return primitives::overlaps(aabb, getBounding());
  }

  bool Form::isSolid() const noexcept {
    return false;
  }

  Float Form::getSpanCosts() const noexcept {
    return getIndividualIntersectionCosts();
  }

  ASizeT Form::getOperandBits() const noexcept {
    return Zero<ASizeT>();
  }

  void Form::findSpans(const RayCast &, SpanList &) const noexcept {
  }

  void Form::findMaterialSpans(
      const RayCast &rayCast, const UInt_32 material, const UInt_32 own, SpanList &spansOut
  ) const noexcept {
    if (own == material) {
      findSpans(rayCast, spansOut);
    }
  }

  void Form::spanIntersection(
      const RayCast &rayCast, const SpanBound &bound, FacetIntersection &intersectionOut
  ) const noexcept {
    intersectionOut.msVertex = point(rayCast.ray, bound.distance);
    intersectionOut.vertex = intersectionOut.msVertex;
    intersectionOut.node = this;
  }

  SurfaceDifferentials Form::differentialsAt(const RayCast &, const FacetIntersection &) const noexcept {
    return {};
  }

  bool Form::hasImageMaps() const noexcept {
    return false;
  }

  Float4 Form::filteredNormal(const FacetIntersection &, const Float4 &) const noexcept {
    return Zero<Float4>();
  }

  bool Form::smoothPointAt(const FacetIntersection &, SmoothPoint &) const noexcept {
    return false;
  }

  SurfaceDifferentials Form::spanDifferentials(
      const RayCast &rayCast, const SpanBound &bound, Float4 &normalOut
  ) const noexcept {
    FacetIntersection hit;
    spanIntersection(rayCast, bound, hit);
    normalOut = hit.msSurfaceNormal;
    return differentialsAt(rayCast, hit);
  }
}
