#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <cmath>

namespace primitives::test {
  TEST_CLASS(BoundingSphereTest) {
  public:
    TEST_METHOD(constructsDefault) {
      const BoundingSphere sphere{};
      Assert::IsTrue(
          allTrue(sphere.centerRadius == OneW<Float4>()), L"default centerRadius should be (0,0,0,1)", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromCenterAndRadius) {
      const Float4 center{One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>()};
      const BoundingSphere sphere{center, static_cast<Float>(5)};
      Assert::AreEqual(One<Float>(), x(sphere.centerRadius), L"center x should be 1", LINE_INFO());
      Assert::AreEqual(Two<Float>(), y(sphere.centerRadius), L"center y should be 2", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), z(sphere.centerRadius), L"center z should be 3", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(5), w(sphere.centerRadius), L"radius should be 5", LINE_INFO());
    }

    TEST_METHOD(computesBoundingBox) {
      const BoundingSphere sphere{Zero<Float4>(), Two<Float>()};
      const auto box = bounding(sphere);
      Assert::AreEqual(NegativeTwo<Float>(), x(box.minimum), L"bounding min x should be -2", LINE_INFO());
      Assert::AreEqual(NegativeTwo<Float>(), y(box.minimum), L"bounding min y should be -2", LINE_INFO());
      Assert::AreEqual(NegativeTwo<Float>(), z(box.minimum), L"bounding min z should be -2", LINE_INFO());
      Assert::AreEqual(Two<Float>(), x(box.maximum), L"bounding max x should be 2", LINE_INFO());
      Assert::AreEqual(Two<Float>(), y(box.maximum), L"bounding max y should be 2", LINE_INFO());
      Assert::AreEqual(Two<Float>(), z(box.maximum), L"bounding max z should be 2", LINE_INFO());
    }

    TEST_METHOD(overlapsRayHit) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const BoundingSphere sphere{Zero<Float4>(), One<Float>()};
      Assert::IsTrue(overlaps(rayCast, sphere), L"ray aimed at sphere should overlap", LINE_INFO());
    }

    TEST_METHOD(overlapsRayMiss) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const BoundingSphere sphere{Zero<Float4>(), One<Float>()};
      Assert::IsFalse(overlaps(rayCast, sphere), L"ray aimed away should not overlap", LINE_INFO());
    }

    TEST_METHOD(computesNearestIntersectionHit) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 1), static_cast<Float>(100)};
      const BoundingSphere sphere{Zero<Float4>(), One<Float>()};
      const Float distance = nearestIntersection(rayCast, sphere, Zero<Size2::ValueType>());
      Assert::AreEqual(static_cast<Float>(4), distance, L"nearest intersection should be at distance 4", LINE_INFO());
    }

    TEST_METHOD(computesNearestIntersectionMiss) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const BoundingSphere sphere{Zero<Float4>(), One<Float>()};
      const Float distance = nearestIntersection(rayCast, sphere, Zero<Size2::ValueType>());
      Assert::AreEqual(
          static_cast<Float>(100), distance, L"missed intersection should return maxDistance", LINE_INFO()
      );
    }

    // (a random walk's steps inside a scattering sphere)
    TEST_METHOD(aRayFromInsideLeavesTheSphere) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), Half<Float>(), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const BoundingSphere sphere{Zero<Float4>(), One<Float>()};
      const Float distance = nearestIntersection(rayCast, sphere, One<Size2::ValueType>());
      Assert::AreEqual(Half<Float>(), distance, L"the exit ahead, not the entry behind", LINE_INFO());
    }

    // Rays towards a sphere a fraction of its distance across, from all around and from its middle to beyond its
    // rim, against the crossings in double precision of the same ray
    static void checksCrossingsFarAway(const double cx, const double cy, const double cz, const double radius,
                                       const double range) {
      const BoundingSphere sphere{
          Float4{static_cast<Float>(cx), static_cast<Float>(cy), static_cast<Float>(cz), Zero<Float>()},
          static_cast<Float>(radius)
      };
      const double center[3] = {
          static_cast<double>(x(sphere.centerRadius)), static_cast<double>(y(sphere.centerRadius)),
          static_cast<double>(z(sphere.centerRadius))
      };
      const auto r = static_cast<double>(w(sphere.centerRadius));
      constexpr auto Rays = 1024;
      auto hits = 0;
      auto misses = 0;
      for (auto i = 0; i < Rays; ++i) {
        // a direction of a spiral over the sphere, a perpendicular turned around it, the offset from 0 to 1.2 radii
        const auto height = 1.0 - 2.0 * (i + 0.5) / Rays;
        const auto ring = std::sqrt(1.0 - height * height);
        const auto azimuth = 2.399963229728653 * i;
        const double u[3] = {ring * std::cos(azimuth), height, ring * std::sin(azimuth)};
        const auto turn = 0.7 * i;
        const double side[3] = {-std::sin(azimuth), 0.0, std::cos(azimuth)};
        const double up[3] = {
            u[1] * side[2] - u[2] * side[1], u[2] * side[0] - u[0] * side[2], u[0] * side[1] - u[1] * side[0]
        };
        const auto offset = 1.2 * r * ((i * 37) % Rays) / Rays;
        double target[3], start[3];
        for (auto k = 0; k < 3; ++k) {
          target[k] = center[k] + offset * (std::cos(turn) * side[k] + std::sin(turn) * up[k]);
          start[k] = target[k] - range * u[k];
        }
        const Float4 origin{
            static_cast<Float>(start[0]), static_cast<Float>(start[1]), static_cast<Float>(start[2]), One<Float>()
        };
        const Float4 towards{
            static_cast<Float>(target[0]), static_cast<Float>(target[1]), static_cast<Float>(target[2]), One<Float>()
        };
        const Ray ray{origin, normalize3(towards - origin)};
        const auto found = crossings(ray, sphere);

        // the same ray's crossings: |o + t d - c|^2 = r^2
        const double o[3] = {
            static_cast<double>(x(ray.origin)) - center[0], static_cast<double>(y(ray.origin)) - center[1],
            static_cast<double>(z(ray.origin)) - center[2]
        };
        const double d[3] = {
            static_cast<double>(x(ray.direction)), static_cast<double>(y(ray.direction)),
            static_cast<double>(z(ray.direction))
        };
        const auto a = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        const auto nearest = -(o[0] * d[0] + o[1] * d[1] + o[2] * d[2]) / a;
        auto sqrApart = 0.0;
        for (auto k = 0; k < 3; ++k) {
          sqrApart += (o[k] + nearest * d[k]) * (o[k] + nearest * d[k]);
        }
        const auto apart = std::sqrt(sqrApart) / r;
        const auto hit = x(found) > Zero<Float>();
        if (apart < 0.999) {
          Assert::IsTrue(hit, L"a ray inside the rim should cross the sphere", LINE_INFO());
        }
        if (apart > 1.001) {
          Assert::IsFalse(hit, L"a ray beyond the rim should miss the sphere", LINE_INFO());
        }
        if (!hit) {
          ++misses;
          continue;
        }
        ++hits;
        // either crossing lies on the sphere, within a thousandth of its radius
        for (const auto distance : {static_cast<double>(x(found)), static_cast<double>(y(found))}) {
          auto sqrLength = 0.0;
          for (auto k = 0; k < 3; ++k) {
            sqrLength += (o[k] + distance * d[k]) * (o[k] + distance * d[k]);
          }
          Assert::IsTrue(
              std::abs(std::sqrt(sqrLength) / r - 1.0) < 1e-3, L"a crossing should lie on the sphere", LINE_INFO()
          );
        }
        if (apart < 0.99) {
          const auto half = std::sqrt((r * r - sqrApart) / a);
          Assert::IsTrue(
              std::abs(static_cast<double>(x(found)) - (nearest - half)) < 2e-3 * r,
              L"the entry should be the one in double precision", LINE_INFO()
          );
          Assert::IsTrue(
              std::abs(static_cast<double>(y(found)) - (nearest + half)) < 2e-3 * r,
              L"the exit should be the one in double precision", LINE_INFO()
          );
        }
      }
      Assert::IsTrue(hits > Rays / 2 && misses > Rays / 10, L"rays should both cross and miss", LINE_INFO());
    }

    TEST_METHOD(crossesUnitSphereAThousandthOfItsDistanceAcross) {
      checksCrossingsFarAway(0.0, 0.0, 0.0, 1.0, 2000.0);
    }

    TEST_METHOD(crossesSmallSphereFarAway) {
      // a CSG layer's sphere among 10^5, seen from 3.5 away
      checksCrossingsFarAway(0.3, -0.2, 0.45, 0.0025, 3.5);
    }

    TEST_METHOD(signedDistanceIsTheCentersLessTheRadius) {
      const BoundingSphere sphere{at(1, 2, 3), Two<Float>()};
      assertDistance(NegativeTwo<Float>(), signedDistance(sphere, at(1, 2, 3)), L"the center");
      assertDistance(NegativeOne<Float>(), signedDistance(sphere, at(1, 1, 3)), L"inside");
      assertDistance(Zero<Float>(), signedDistance(sphere, at(3, 2, 3)), L"on the surface");
      assertDistance(static_cast<Float>(3), signedDistance(sphere, at(1, 2, 8)), L"outside");
      assertDistance(static_cast<Float>(3), signedDistance(sphere, at(4, 6, 3)), L"outside, off the axes");
      const auto point = at(0.3, 2.5, 3.6);
      Assert::AreEqual(
          signedDistance(sphere, point), signedDistance(sphere, replaceW(point, static_cast<Float>(7))),
          L"whatever the point's w", LINE_INFO()
      );
      const GeometryProbe::Distance distance = [=](const Float4 &where) { return signedDistance(sphere, where); };
      assertUnitGradient(distance, at(1.5, 2.2, 2.6), L"inside");
      assertUnitGradient(distance, at(-2, 4, 1), L"outside");
    }

    // The sphere's test takes directions of the length 1: the checks' rays by their units. A ray that starts inside
    // gets the entry behind it unless front faces are culled (GeometryProbe::entryBehindStart).
    TEST_METHOD(matchesItsSignedDistance) {
      const BoundingSphere sphere{at(0.3, -0.2, 0.1), static_cast<Float>(0.8)};
      assertMatchesSignedDistance({
          bounding(sphere), [=](const Float4 &point) { return signedDistance(sphere, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto length = length3(rayCast.ray.direction);
            const RayCast unit{
                Ray{rayCast.ray.origin, rayCast.ray.direction / Float4(length)}, rayCast.cullingMask,
                rayCast.originIds, rayCast.maxDistance * length
            };
            const auto distance = nearestIntersection(unit, sphere, originId);
            return GeometryProbe::Hit{
                distance < unit.maxDistance ? distance / length : rayCast.maxDistance, Zero<Float4>()
            };
          },
          [=](const Ray &ray) {
            // negative infinity where it misses
            const auto length = Float4(length3(ray.direction));
            const auto span = crossings(Ray{ray.origin, ray.direction / length}, sphere);
            return select(span == NegativeInfinity<Float4>(), OneX<Float4>(), span / length);
          },
          GeometryProbe::Gradient::None, true
      });
    }
  };
}
