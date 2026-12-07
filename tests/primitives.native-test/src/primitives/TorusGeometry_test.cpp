#include "primitives_tests.h"

#include "geometry_ray_checks.h"

namespace primitives::test {
  TEST_CLASS(TorusGeometryTest) {
    static GeometryProbe probeOf(const TorusGeometry &torus) {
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
    TEST_METHOD(signedDistanceIsTheCenterLinesLessTheTube) {
      const TorusGeometry torus(static_cast<Float>(0.25));
      assertDistance(static_cast<Float>(-0.25), signedDistance(torus, at(0.75, 0, 0)), L"on the center line");
      assertDistance(Zero<Float>(), signedDistance(torus, at(1, 0, 0)), L"on the outer rim");
      assertDistance(Zero<Float>(), signedDistance(torus, at(0, 0.25, -0.75)), L"on the top");
      assertDistance(Half<Float>(), signedDistance(torus, at(0, 0, 0)), L"in the hole");
      assertDistance(Two<Float>(), signedDistance(torus, at(0, 0, 3)), L"beyond the rim");
      assertDistance(static_cast<Float>(1.75), signedDistance(torus, at(0.75, 2, 0)), L"above the tube");
      const auto point = at(0.3, 0.1, -0.6);
      Assert::AreEqual(
          signedDistance(torus, point), signedDistance(torus, replaceW(point, static_cast<Float>(7))),
          L"whatever the point's w", LINE_INFO()
      );
    }

    TEST_METHOD(signedDistanceIsExact) {
      const auto probe = probeOf(TorusGeometry(static_cast<Float>(0.25)));
      assertUnitGradient(probe.distance, at(0.3, 0.2, -0.4), L"in the hole");
      assertUnitGradient(probe.distance, at(0.6, 0.05, 0.5), L"in the tube");
      assertUnitGradient(probe.distance, at(-2, 1, 0.5), L"outside");
    }

    TEST_METHOD(matchesItsSignedDistance) {
      for (const auto tubeRadius : {0.25, 0.1, 0.02, 0.4, 0.5}) {
        assertMatchesSignedDistance(probeOf(TorusGeometry(static_cast<Float>(tubeRadius))));
      }
    }
  };
}
