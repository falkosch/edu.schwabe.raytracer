#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <cmath>

namespace primitives::test {
  TEST_CLASS(CappedTorusGeometryTest) {
    static GeometryProbe probeOf(const CappedTorusGeometry &torus) {
      return {
          bounding(torus), [=](const Float4 &point) { return signedDistance(torus, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto distance = nearestIntersection(rayCast, torus, originId);
            return GeometryProbe::Hit{distance, normalAt(torus, point(rayCast.ray, distance))};
          },
          {}
      };
    }

  public:
    TEST_METHOD(signedDistanceIsTheArcsOrAnEndsLessTheTube) {
      // half a torus: the arc towards -z, its ends at x = +-0.75
      const CappedTorusGeometry torus(static_cast<Float>(0.25), Half<Float>() * Pi<Float>());
      assertDistance(static_cast<Float>(-0.25), signedDistance(torus, at(0, 0, -0.75)), L"on the center line");
      assertDistance(Zero<Float>(), signedDistance(torus, at(0, 0, -1)), L"on the outer rim");
      assertDistance(static_cast<Float>(-0.25), signedDistance(torus, at(-0.75, 0, 0)), L"an end's center");
      assertDistance(Zero<Float>(), signedDistance(torus, at(0.75, 0, 0.25)), L"on an end's sphere");
      assertDistance(static_cast<Float>(0.75), signedDistance(torus, at(0.75, 0, 1)), L"beyond an end");
      assertDistance(
          std::sqrt(static_cast<Float>(1.125)) - static_cast<Float>(0.25), signedDistance(torus, at(0, 0, 0.75)),
          L"between the ends, where the whole torus has its tube"
      );
      assertDistance(Half<Float>(), signedDistance(torus, at(0, 0, 0)), L"in the middle");
    }

    TEST_METHOD(signedDistanceIsExact) {
      const auto probe = probeOf(CappedTorusGeometry(static_cast<Float>(0.25), One<Float>()));
      assertUnitGradient(probe.distance, at(0.1, 0.05, -0.7), L"in the tube");
      assertUnitGradient(probe.distance, at(0.8, 0.3, 0.6), L"beyond an end");
      assertUnitGradient(probe.distance, at(-0.4, 1, -2), L"outside");
    }

    TEST_METHOD(matchesItsSignedDistance) {
      const Float2 shapes[] = {
          Float2(static_cast<Float>(0.25), static_cast<Float>(2.3561945)),
          Float2(static_cast<Float>(0.25), One<Float>()), Float2(static_cast<Float>(0.1), static_cast<Float>(3)),
          Float2(static_cast<Float>(0.4), static_cast<Float>(2.9)),
          Float2(static_cast<Float>(0.3), static_cast<Float>(0.2))
      };
      for (const auto &shape : shapes) {
        assertMatchesSignedDistance(probeOf(CappedTorusGeometry(x(shape), y(shape))));
      }
    }
  };
}
