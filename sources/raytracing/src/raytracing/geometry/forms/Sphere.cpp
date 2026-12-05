#include "raytracing/geometry/forms/Sphere.h"
#include "../../../stdafx.h"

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
    [[nodiscard]] Float computeFacetIntersection(
        const Float d, const RayCast &rayCast, const Sphere &s, FacetIntersection &intersectionOut
    ) noexcept {
      if (outOfReach(rayCast, d)) {
        return rayCast.maxDistance;
      }
      const Float4 msVertex = point(rayCast.ray, d);
      const Float4 normal = normalize3(msVertex - s.bounding.centerRadius);
      intersectionOut.msVertex = msVertex;
      intersectionOut.msSurfaceNormal = normal;
      intersectionOut.vertex = msVertex;
      intersectionOut.surfaceNormal = normal;
      intersectionOut.smoothedNormal = normal;
      intersectionOut.texCoords = mapSpherical(normal);
      intersectionOut.node = &s;
      return d;
    }
  }

  Float Sphere::findNearestIntersection(
      const RayCast &rayCast, const FacetIntersection *const, FacetIntersection &intersectionOut
  ) const noexcept {
    return computeFacetIntersection(
        nearestIntersection(rayCast, bounding, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
    );
  }

  Float Sphere::findAnyIntersection(
      const RayCast &rayCast, const FacetIntersection *const, FacetIntersection &intersectionOut
  ) const noexcept {
    return computeFacetIntersection(
        nearestIntersection(rayCast, bounding, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
    );
  }
}
