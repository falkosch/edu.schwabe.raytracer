#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <cmath>

namespace primitives::test {
  TEST_CLASS(CappedConeGeometryTest) {
    static GeometryProbe probeOf(const CappedConeGeometry &cone) {
      return {
          bounding(cone), [=](const Float4 &point) { return signedDistance(cone, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto [distance, surface] = nearestIntersection(rayCast, cone, originId);
            return GeometryProbe::Hit{distance, normalAt(cone, point(rayCast.ray, distance), surface)};
          },
          [=](const Ray &ray) { return crossings(ray, cone).span; }
      };
    }

  public:
    TEST_METHOD(signedDistanceOfACylinder) {
      const CappedConeGeometry cylinder(One<Float>(), One<Float>());
      assertDistance(NegativeOne<Float>(), signedDistance(cylinder, at(0, 0, 0)), L"the center");
      assertDistance(-Half<Float>(), signedDistance(cylinder, at(0.3, 0, -0.4)), L"inside, nearest to the side");
      assertDistance(static_cast<Float>(-0.25), signedDistance(cylinder, at(0.1, -0.75, 0)), L"above the bottom");
      assertDistance(Zero<Float>(), signedDistance(cylinder, at(0.6, 0.3, 0.8)), L"on the side");
      assertDistance(Two<Float>(), signedDistance(cylinder, at(0.2, 3, 0.1)), L"above the top");
      assertDistance(static_cast<Float>(5), signedDistance(cylinder, at(0, -5, 4)), L"beyond the bottom's rim");
    }

    TEST_METHOD(signedDistanceOfACone) {
      // the apex at the top: the side runs from (1, -1) to (0, 1) in the meridian plane
      const CappedConeGeometry cone(One<Float>(), Zero<Float>());
      assertDistance(Zero<Float>(), signedDistance(cone, at(0, 0, -0.5)), L"on the side");
      assertDistance(One<Float>(), signedDistance(cone, at(0, 2, 0)), L"above the apex");
      assertDistance(
          static_cast<Float>(-0.5 / std::sqrt(1.25)), signedDistance(cone, at(0, 0, 0)), L"the center, from the side"
      );
      assertDistance(
          static_cast<Float>(std::sqrt(1.25)), signedDistance(cone, at(1.5, 0.5, 0)),
          L"off the middle of the side along its normal"
      );
    }

    TEST_METHOD(signedDistanceIsExact) {
      const auto probe = probeOf(CappedConeGeometry(static_cast<Float>(0.2), static_cast<Float>(0.9)));
      assertUnitGradient(probe.distance, at(0.1, 0.3, 0.05), L"inside");
      assertUnitGradient(probe.distance, at(2, 0.3, -0.1), L"beside it");
      assertUnitGradient(probe.distance, at(0.3, 3, 0.2), L"above the top");
      assertUnitGradient(probe.distance, at(2, -3, 0.2), L"beyond the bottom's rim");
    }

    TEST_METHOD(matchesItsSignedDistance) {
      const Float2 shapes[] = {
          One<Float2>(), Float2(One<Float>(), Half<Float>()), OneX<Float2>(),
          Float2(static_cast<Float>(0.2), static_cast<Float>(0.9))
      };
      for (const auto &radii : shapes) {
        assertMatchesSignedDistance(probeOf(CappedConeGeometry(x(radii), y(radii))));
      }
    }
  };
}
