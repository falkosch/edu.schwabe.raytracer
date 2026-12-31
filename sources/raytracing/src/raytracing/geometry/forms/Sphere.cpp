#include "raytracing/geometry/forms/Sphere.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/spherical_differentials.h"
#include "raytracing/geometry/forms/convex_span.h"

#include <cassert>

namespace raytracer {
  Sphere::Sphere() noexcept : bounding(OneW<Float4>(), One<Float>()) {
  }

  Sphere::Sphere(const BoundingSphere &boundingSphere) noexcept : bounding(boundingSphere) {
  }

  Sphere::Sphere(const Float4 &center, const Float radius) noexcept : bounding(center, radius) {
    assert(radius > Zero<Float>());
  }

  Sphere::~Sphere() = default;

  AxisAlignedBoundingBox Sphere::getBounding() const noexcept {
    return primitives::bounding(bounding);
  }

  namespace {
      void
      surfaceAt(const Float d, const RayCast& rayCast, const Sphere& s, FacetIntersection& intersectionOut) noexcept
      {
          const Float4 msVertex = point(rayCast.ray, d);
          const Float4 normal = normalize3(msVertex - s.bounding.centerRadius);
          intersectionOut.msVertex = msVertex;
          intersectionOut.msSurfaceNormal = normal;
          intersectionOut.vertex = msVertex;
          intersectionOut.surfaceNormal = normal;
          intersectionOut.smoothedNormal = normal;
          intersectionOut.texCoords = mapSpherical(normal);
          intersectionOut.node = &s;
      }

    [[nodiscard]] Float computeFacetIntersection(
        const Float d, const RayCast &rayCast, const Sphere &s, FacetIntersection &intersectionOut
    ) noexcept {
      if (outOfReach(rayCast, d)) {
        return rayCast.maxDistance;
      }
      surfaceAt(d, rayCast, s, intersectionOut);
      return d;
    }
  }

  Float Sphere::findNearestIntersection(
      const RayCast &rayCast, const FacetIntersection *const, FacetIntersection &intersectionOut
  ) const noexcept {
    ARCH_INLINE_CALLS return computeFacetIntersection(
        nearestIntersection(rayCast, bounding, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
    );
  }

  Float Sphere::findAnyIntersection(
      const RayCast &rayCast, const FacetIntersection *const, FacetIntersection &intersectionOut
  ) const noexcept {
    ARCH_INLINE_CALLS return computeFacetIntersection(
        nearestIntersection(rayCast, bounding, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
    );
  }

  bool Sphere::isSolid() const noexcept {
    return true;
  }

  void Sphere::findSpans(const RayCast &rayCast, SpanList &spansOut) const noexcept {
    // the sphere's test takes a direction of length 1: its distances are per that length
    const auto perLength = rlength3v(rayCast.ray.direction);
    const auto unitRay = Ray(rayCast.ray.origin, rayCast.ray.direction * perLength);
    addConvexSpan(
        rayCast, crossings(unitRay, bounding) * perLength, reinterpret_cast<ASizeT>(this), Zero<UInt_32>(),
        Zero<UInt_32>(), spansOut
    );
  }

  void Sphere::spanIntersection(
      const RayCast &rayCast, const SpanBound &bound, FacetIntersection &intersectionOut
  ) const noexcept {
    surfaceAt(bound.distance, rayCast, *this, intersectionOut);
  }

  SurfaceDifferentials Sphere::differentialsAt(const RayCast &, const FacetIntersection &hit) const noexcept {
    return sphericalDifferentials(
        hit.msVertex - bounding.centerRadius, One<Float>() / w(bounding.centerRadius)
    );
  }
}
