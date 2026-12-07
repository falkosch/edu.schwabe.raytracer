#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <cmath>

namespace primitives::test {
  TEST_CLASS(QuarticSphereGeometryTest) {
    static GeometryProbe probe() {
      const QuarticSphereGeometry sphere;
      return {
          bounding(sphere), [=](const Float4 &point) { return signedDistance(sphere, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto distance = nearestIntersection(rayCast, sphere, originId);
            return GeometryProbe::Hit{distance, normalAt(sphere, point(rayCast.ray, distance))};
          },
          [=](const Ray &ray) { return crossings(ray, sphere); }, GeometryProbe::Gradient::Direction
      };
    }

  public:
    TEST_METHOD(signedDistanceIsExactAlongTheAxes) {
      const QuarticSphereGeometry sphere;
      assertDistance(NegativeOne<Float>(), signedDistance(sphere, at(0, 0, 0)), L"the center");
      assertDistance(Zero<Float>(), signedDistance(sphere, at(0, -1, 0)), L"where it touches its box");
      assertDistance(-Half<Float>(), signedDistance(sphere, at(0, 0, 0.5)), L"inside");
      assertDistance(Two<Float>(), signedDistance(sphere, at(3, 0, 0)), L"outside");
    }

    TEST_METHOD(signedDistanceIsABoundElsewhere) {
      // on the diagonals the surface lies at 3^(-1/4) in each coordinate
      const QuarticSphereGeometry sphere;
      const auto onDiagonal = std::pow(3.0, -0.25);
      assertDistance(
          Zero<Float>(), signedDistance(sphere, at(onDiagonal, onDiagonal, -onDiagonal)), L"on the surface"
      );
      const auto bound = signedDistance(sphere, at(1, 1, 1));
      const auto exact = static_cast<Float>(std::sqrt(3.0) * (1.0 - onDiagonal));
      assertDistance(static_cast<Float>(std::pow(3.0, 0.25) - 1.0), bound, L"the norm less 1");
      Assert::IsTrue(bound > Zero<Float>() && bound < exact, L"less than the way to the surface", LINE_INFO());
      Assert::IsTrue(bound * static_cast<Float>(1.32) > exact, L"which is 1.32 times as far at most", LINE_INFO());
      assertNeverSteeperThanOne(probe());
    }

    TEST_METHOD(matchesItsSignedDistance) {
      assertMatchesSignedDistance(probe());
    }
  };
}
