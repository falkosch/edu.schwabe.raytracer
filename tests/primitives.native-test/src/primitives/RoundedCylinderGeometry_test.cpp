#include "primitives_tests.h"

#include "geometry_ray_checks.h"

namespace primitives::test {
  TEST_CLASS(RoundedCylinderGeometryTest) {
    static GeometryProbe probeOf(const RoundedCylinderGeometry &cylinder) {
      return {
          bounding(cylinder), [=](const Float4 &point) { return signedDistance(cylinder, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto distance = nearestIntersection(rayCast, cylinder, originId);
            return GeometryProbe::Hit{distance, normalAt(cylinder, point(rayCast.ray, distance))};
          },
          [=](const Ray &ray) { return crossings(ray, cylinder); }
      };
    }

  public:
    TEST_METHOD(signedDistanceIsTheCoresLessTheRounding) {
      // the core has the radius 0.75 and reaches to y = +-0.75
      const RoundedCylinderGeometry cylinder(One<Float>(), static_cast<Float>(0.25));
      assertDistance(NegativeOne<Float>(), signedDistance(cylinder, at(0, 0, 0)), L"the center");
      assertDistance(static_cast<Float>(-0.25), signedDistance(cylinder, at(0, 0.75, 0.3)), L"below the top");
      assertDistance(Zero<Float>(), signedDistance(cylinder, at(0, 0.2, -1)), L"on the side");
      assertDistance(Zero<Float>(), signedDistance(cylinder, at(0.3, -1, 0.2)), L"on the bottom");
      assertDistance(Two<Float>(), signedDistance(cylinder, at(3, 0, 0)), L"beside it");
      assertDistance(static_cast<Float>(4.75), signedDistance(cylinder, at(0, 4.75, -3.75)), L"beyond the rim");
      assertDistance(
          Zero<Float>(), signedDistance(cylinder, at(0.75 + 0.25 * 0.6, 0.75 + 0.25 * 0.8, 0)), L"on the rim"
      );
    }

    TEST_METHOD(signedDistanceIsExact) {
      const auto probe = probeOf(RoundedCylinderGeometry());
      assertUnitGradient(probe.distance, at(0.4, 0.1, -0.3), L"inside, nearest to the side");
      assertUnitGradient(probe.distance, at(0.1, 0.7, -0.1), L"inside, nearest to the top");
      assertUnitGradient(probe.distance, at(2, -3, 0.2), L"beyond the rim");
    }

    TEST_METHOD(aRayInACapsPlaneIsInsideTheSameBothWays) {
      const RoundedCylinderGeometry cylinder(One<Float>(), static_cast<Float>(0.25));
      const auto spanOf = [&](const Ray &ray) { return crossings(ray, cylinder); };
      for (const auto height : {1.0, -1.0, 0.75, -0.75, 0.5}) {
        assertSameSpanBothWays(spanOf, at(-3, height, 0.2), OneX<Float4>(), L"along the caps");
      }
      // (a graze over the flat top touches the rims' rounding without entering: a hit or none, by the rounding)
      // between the caps, through the rounding: the sharp cylinder's chord less what the rims take
      const auto span = spanOf(Ray(at(-3, 0.5, 0), OneX<Float4>()));
      Assert::AreEqual(Two<Float>(), x(span), static_cast<Float>(1e-3), L"from the side");
      Assert::AreEqual(static_cast<Float>(4), y(span), static_cast<Float>(1e-3), L"to the side");
    }

    TEST_METHOD(matchesItsSignedDistance) {
      const Float2 shapes[] = {
          Float2(One<Float>(), static_cast<Float>(0.25)),
          Float2(One<Float>(), static_cast<Float>(0.02)),
          Half<Float2>(),
          One<Float2>(),
          Float2(static_cast<Float>(0.3), static_cast<Float>(0.25)),
          OneX<Float2>()
      };
      for (const auto &shape : shapes) {
        assertMatchesSignedDistance(probeOf(RoundedCylinderGeometry(x(shape), y(shape))));
      }
    }
  };
}
