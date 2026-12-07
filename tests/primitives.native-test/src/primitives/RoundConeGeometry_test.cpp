#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <cmath>

namespace primitives::test {
  TEST_CLASS(RoundConeGeometryTest) {
    static GeometryProbe probeOf(const RoundConeGeometry &cone) {
      return {
          bounding(cone), [=](const Float4 &point) { return signedDistance(cone, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto distance = nearestIntersection(rayCast, cone, originId);
            return GeometryProbe::Hit{distance, normalAt(cone, point(rayCast.ray, distance))};
          },
          [=](const Ray &ray) { return crossings(ray, cone); }
      };
    }

  public:
    TEST_METHOD(signedDistanceOfACapsule) {
      const RoundConeGeometry capsule(Half<Float>(), Half<Float>());
      assertDistance(-Half<Float>(), signedDistance(capsule, at(0, 0.3, 0)), L"on the axis");
      assertDistance(Zero<Float>(), signedDistance(capsule, at(0, -0.2, 0.5)), L"on the side");
      assertDistance(Zero<Float>(), signedDistance(capsule, at(0, 1, 0)), L"on the top");
      assertDistance(static_cast<Float>(1.5), signedDistance(capsule, at(-2, 0, 0)), L"beside it");
      assertDistance(Two<Float>(), signedDistance(capsule, at(0, -3, 0)), L"below it");
      assertDistance(static_cast<Float>(4.5), signedDistance(capsule, at(3, 4.5, 0)), L"from the top sphere");
    }

    TEST_METHOD(signedDistanceOfSpheresOfTwoSizes) {
      // the bottom sphere around y = -0.3, the top one around y = 0.8; the side leans by the sine 0.5 / 1.1
      const RoundConeGeometry cone(static_cast<Float>(0.7), static_cast<Float>(0.2));
      assertDistance(static_cast<Float>(-0.7), signedDistance(cone, at(0, -0.3, 0)), L"the bottom sphere's center");
      assertDistance(Zero<Float>(), signedDistance(cone, at(0, -1, 0)), L"the bottom");
      assertDistance(Zero<Float>(), signedDistance(cone, at(0, 1, 0)), L"the top");
      assertDistance(static_cast<Float>(1.3), signedDistance(cone, at(0, -0.3, 2)), L"beside the bottom sphere");
      const auto sine = 0.5 / 1.1;
      const auto cosine = std::sqrt(1.0 - sine * sine);
      assertDistance(
          static_cast<Float>(0.25), signedDistance(cone, at(0.95 * cosine, -0.3 + 0.95 * sine, 0)),
          L"off the side where it leaves the bottom sphere"
      );

      // a sphere that fills the form holds the other one
      const RoundConeGeometry filled(One<Float>(), Half<Float>());
      assertDistance(NegativeOne<Float>(), signedDistance(filled, at(0, 0, 0)), L"a sphere's center");
      assertDistance(One<Float>(), signedDistance(filled, at(0, 2, 0)), L"above a sphere");
    }

    TEST_METHOD(signedDistanceIsExact) {
      const auto probe = probeOf(RoundConeGeometry(static_cast<Float>(0.7), static_cast<Float>(0.2)));
      assertUnitGradient(probe.distance, at(0.3, 0.2, -0.1), L"inside");
      assertUnitGradient(probe.distance, at(2, 0.3, -0.1), L"beside it");
      assertUnitGradient(probe.distance, at(0.5, 3, 0.2), L"above it");
      assertUnitGradient(probe.distance, at(0.5, -2, 0.2), L"below it");
    }

    TEST_METHOD(matchesItsSignedDistance) {
      const Float2 shapes[] = {
          Half<Float2>(), Float2(static_cast<Float>(0.7), static_cast<Float>(0.2)),
          Float2(static_cast<Float>(0.1), static_cast<Float>(0.4)), Float2(One<Float>(), Half<Float>()),
          Float2(Half<Float>(), Zero<Float>())
      };
      for (const auto &radii : shapes) {
        assertMatchesSignedDistance(probeOf(RoundConeGeometry(x(radii), y(radii))));
      }
    }
  };
}
