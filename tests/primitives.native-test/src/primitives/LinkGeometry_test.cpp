#include "primitives_tests.h"

#include "geometry_ray_checks.h"

namespace primitives::test {
  TEST_CLASS(LinkGeometryTest) {
    static GeometryProbe probeOf(const LinkGeometry &link) {
      return {
          bounding(link), [=](const Float4 &point) { return signedDistance(link, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto distance = nearestIntersection(rayCast, link, originId);
            return GeometryProbe::Hit{distance, normalAt(link, point(rayCast.ray, distance))};
          },
          {}
      };
    }

  public:
    TEST_METHOD(signedDistanceIsTheStadiumsLessTheTube) {
      // the half circles of the radius 0.375 around x = +-0.5
      const LinkGeometry link(Half<Float>(), static_cast<Float>(0.125));
      assertDistance(static_cast<Float>(-0.125), signedDistance(link, at(0.2, 0, 0.375)), L"a straight part's line");
      assertDistance(static_cast<Float>(-0.125), signedDistance(link, at(-0.875, 0, 0)), L"on a half circle");
      assertDistance(Zero<Float>(), signedDistance(link, at(0, 0, -0.5)), L"on a straight part");
      assertDistance(Zero<Float>(), signedDistance(link, at(1, 0, 0)), L"on an end");
      assertDistance(static_cast<Float>(0.25), signedDistance(link, at(0, 0, 0)), L"in the hole");
      assertDistance(Two<Float>(), signedDistance(link, at(-3, 0, 0)), L"beyond an end");
      assertDistance(static_cast<Float>(0.875), signedDistance(link, at(0.3, 1, -0.375)), L"above a straight part");
    }

    TEST_METHOD(signedDistanceIsExact) {
      const auto probe = probeOf(LinkGeometry(Half<Float>(), static_cast<Float>(0.125)));
      assertUnitGradient(probe.distance, at(0.2, 0.05, 0.3), L"in a straight part");
      assertUnitGradient(probe.distance, at(0.8, 0.02, 0.2), L"in a half circle");
      assertUnitGradient(probe.distance, at(-2, 1, 0.5), L"outside");
    }

    TEST_METHOD(matchesItsSignedDistance) {
      const Float2 shapes[] = {
          Float2(Half<Float>(), static_cast<Float>(0.15)), Float2(static_cast<Float>(0.3), static_cast<Float>(0.05)),
          Float2(One<Float>(), static_cast<Float>(0.25)), Float2(static_cast<Float>(0.9), static_cast<Float>(0.4)),
          Float2(Half<Float>(), static_cast<Float>(0.02))
      };
      for (const auto &shape : shapes) {
        assertMatchesSignedDistance(probeOf(LinkGeometry(x(shape), y(shape))));
      }
    }
  };
}
