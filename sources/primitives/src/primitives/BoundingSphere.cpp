#include "primitives/BoundingSphere.h"

using namespace vectorization;

namespace primitives {
  BoundingSphere::BoundingSphere() noexcept : centerRadius(OneW<Float4>()) {
  }

  BoundingSphere::BoundingSphere(const Float4 &center, const Float radius) noexcept
      : centerRadius(replaceW(center, radius)) {
  }

  AxisAlignedBoundingBox bounding(const BoundingSphere &sphere) noexcept {
    const auto radius = wwww(sphere.centerRadius);
    return AxisAlignedBoundingBox(oneW(sphere.centerRadius - radius), oneW(sphere.centerRadius + radius));
  }

  namespace {
    inline Float4 computeSphereIntersectionCoefficients(const Ray &ray, const BoundingSphere &sphere) noexcept {
      // geometric method from Real-Time Rendering 3: http://books.google.de/books?id=V1k1V9Ra1FoC&pg=PA741
      const auto sqrRadius = wwww(sphere.centerRadius * sphere.centerRadius);
      const auto originToCenter = zeroW(sphere.centerRadius - ray.origin);
      const auto s = dotv(originToCenter, ray.direction);
      // The center's squared distance from the ray, from the vector between them: |oc|^2 - s^2 loses its digits
      // where the sphere is small for its distance (Haines et al.: "Precision Improvements for Ray/Sphere
      // Intersection", Ray Tracing Gems, 2019)
      const auto rayToCenter = negativeMultiplyAdd(s, ray.direction, originToCenter);
      const auto sqrM = dotv(rayToCenter, rayToCenter);

      // the origin's squared distance from the center is sqrM + s^2
      // (s, sqrM and sqrRadius are broadcasts: one test of the combined mask)
      if (const auto sphereIsBeforeAndOutOfReach = (s < Zero<Float4>()) & (multiplyAdd(s, s, sqrM) > sqrRadius);
          anyTrue(sphereIsBeforeAndOutOfReach | (sqrM > sqrRadius))) {

        return NegativeInfinity<Float4>();
      }

      const auto q = sqrt(sqrRadius - sqrM);
      // d.x = d.z = s - q;
      // d.y = d.w = s + q;
      const auto d = addSubtract(s, q);
      return blend<false, true, false, true>(min(d, yyww(d)), max(xxzz(d), d));
    }

    inline Float4::VectorBoolType testSphereIntersectionCoefficients(const Float4 &c) noexcept {
      // x = t0 < 0 = c.x < 0
      // y = t1 < 0 = c.y < 0
      // z = t0 < 0 = c.z < 0
      // w = t1 < 0 = c.w < 0
      return c < Zero<Float4>();
    }
  }

  bool overlaps(const RayCast &rayCast, const BoundingSphere &sphere) noexcept {
    const auto coefficients = computeSphereIntersectionCoefficients(rayCast.ray, sphere);
    const auto check = testSphereIntersectionCoefficients(coefficients);
    // overlaps if coefficients.y >= 0 and (coefficients.x < 0 or ray reaches front of the sphere)
    return !!x(andnot(andnot(check, outOfReach(rayCast, coefficients)), !yyyy(check)));
  }

  Float
  nearestIntersection(const RayCast &rayCast, const BoundingSphere &sphere, const Size2::ValueType originId) noexcept {
    const auto coefficients = computeSphereIntersectionCoefficients(rayCast.ray, sphere);

    // rayCast starts behind the sphere
    if (const auto check = testSphereIntersectionCoefficients(coefficients); y(check)) {
      return rayCast.maxDistance;
    }

    // A ray that starts on the sphere starts at t.x or behind it, and at t.y where it leaves the sphere: where the
    // middle between both isn't ahead.
    const auto selfOccluded = convert<Float4::VectorBoolType>(selfOcclusion(rayCast, originId));
    const auto leaving = coefficients + yxwz(coefficients) <= Zero<Float4>();

    // reject t.y if backface culled or selfOccluded
    const auto ty = yyww(coefficients);
    const auto tt =
        blendMasked(ty, Float4(rayCast.maxDistance), (selfOccluded & leaving) | backfaceCulledv(rayCast));

    // reject t.x if frontfaceCulled or selfOccluded, or behind a ray that starts inside the sphere
    return x(blendMasked(
        coefficients, tt, selfOccluded | frontfaceCulledv(rayCast) | (coefficients < Zero<Float4>())
    ));
  }

  Float4 crossings(const Ray &ray, const BoundingSphere &sphere) noexcept {
    return computeSphereIntersectionCoefficients(ray, sphere);
  }

  Float signedDistance(const BoundingSphere &sphere, const Float4 &point) noexcept {
    return x(length3v(point - sphere.centerRadius) - wwww(sphere.centerRadius));
  }
}
