#include "raytracing/geometry/forms/Plane.h"
#include "../../../stdafx.h"

namespace raytracer {
  Plane::Plane() noexcept {
    reconstructFacetEdgesFromPlaneEquation(plane.normalDistance);
  }

  Plane::Plane(const Float4 &origin, const Float4 &normal) noexcept : plane(origin, normal) {
    reconstructFacetEdgesFromPlaneEquation(plane.normalDistance);
  }

  Plane::Plane(const Float4 &origin, const FacetEdges &baseVectorsIn) noexcept
      : plane(origin, cross3(baseVectorsIn.edge1, baseVectorsIn.edge2)), baseVectors(baseVectorsIn) {
  }

  Plane::Plane(const Float4 &planeEquation) noexcept : plane(planeEquation) {
    reconstructFacetEdgesFromPlaneEquation(planeEquation);
  }

  Plane::~Plane() = default;

  bool Plane::isInfinite() const noexcept {
    return true;
  }

  std::optional<Form::PlaneReach> Plane::planeReach() const noexcept {
    return PlaneReach{plane.normalDistance, Zero<Float>()};
  }

  void Plane::reconstructFacetEdgesFromPlaneEquation(const Float4 &planeEquation) noexcept {
    // choose an axis that is not linear or co-linear to plane-normal
    // and construct a perpendicular vector with it
    const Float4 normal = zeroW(planeEquation);
    const Float4 base0 = cross3(
        normal, select(One<Float4>() - xxxx(normal * normal) < Epsilon<Float4>(), OneX<Float4>(), OneY<Float4>())
    );
    baseVectors.edge1 = base0;
    // find another perpendicular vector
    baseVectors.edge2 = cross3(normal, base0);
  }

  namespace {
    void surfaceAt(const Float d, const RayCast &rayCast, const Plane &p, FacetIntersection &intersectionOut) noexcept {
      const Float4 msVertex = point(rayCast.ray, d);
      const Float4 normal = zeroW(p.plane.normalDistance);
      intersectionOut.msVertex = msVertex;
      intersectionOut.msSurfaceNormal = normal;
      intersectionOut.vertex = msVertex;
      intersectionOut.surfaceNormal = normal;
      intersectionOut.smoothedNormal = normal;
      intersectionOut.texCoords = mapOrthogonal(msVertex, p.baseVectors.edge1, p.baseVectors.edge2);
      intersectionOut.node = &p;
    }

    [[nodiscard]] Float computeFacetIntersection(
        const Float d, const RayCast &rayCast, const Plane &p, FacetIntersection &intersectionOut
    ) noexcept {
      if (outOfReach(rayCast, d)) {
        return rayCast.maxDistance;
      }
      surfaceAt(d, rayCast, p, intersectionOut);
      return d;
    }
  }

  Float Plane::findNearestIntersection(
      const RayCast &rayCast, const FacetIntersection *const, FacetIntersection &intersectionOut
  ) const noexcept {
    return computeFacetIntersection(
        nearestIntersection(rayCast, plane, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
    );
  }

  Float Plane::findAnyIntersection(
      const RayCast &rayCast, const FacetIntersection *const, FacetIntersection &intersectionOut
  ) const noexcept {
    return computeFacetIntersection(
        nearestIntersection(rayCast, plane, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
    );
  }

  bool Plane::isSolid() const noexcept {
    return true;
  }

  void Plane::findSpans(const RayCast &rayCast, SpanList &spansOut) const noexcept {
    // The solid is the half-space behind the plane, where the plane's equation is negative. A ray against the normal
    // enters it, one along the normal leaves it; one that starts on the plane only enters it.
    const auto facing = dot3(rayCast.ray.direction, plane.normalDistance);
    const auto height = dot(rayCast.ray.origin, plane.normalDistance);
    const auto none = Zero<UInt_32>();
    if (selfOcclusion(rayCast, reinterpret_cast<ASizeT>(this))) {
      if (facing < Zero<Float>()) {
        spansOut.add(NegativeInfinity<Float>(), none, Infinity<Float>(), none);
      }
      return;
    }
    if (facing == Zero<Float>()) {
      if (height < Zero<Float>()) {
        spansOut.add(NegativeInfinity<Float>(), none, Infinity<Float>(), none);
      }
      return;
    }
    const auto crossing = -height / facing;
    if (facing < Zero<Float>()) {
      if (!(crossing >= rayCast.maxDistance)) {
        spansOut.add(crossing, none, Infinity<Float>(), none);
      }
    } else if (crossing > Zero<Float>()) {
      spansOut.add(NegativeInfinity<Float>(), none, crossing, none);
    }
  }

  void Plane::spanIntersection(
      const RayCast &rayCast, const SpanBound &bound, FacetIntersection &intersectionOut
  ) const noexcept {
    surfaceAt(bound.distance, rayCast, *this, intersectionOut);
  }

  SurfaceDifferentials Plane::differentialsAt(const RayCast &, const FacetIntersection &) const noexcept {
    return {zeroW(baseVectors.edge1), zeroW(baseVectors.edge2)};
  }
}
