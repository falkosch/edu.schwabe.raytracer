#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <cmath>

namespace primitives::test {
  TEST_CLASS(RoundBoxGeometryTest) {
    static GeometryProbe probeOf(const RoundBoxGeometry &box) {
      return {
          bounding(box), [=](const Float4 &point) { return signedDistance(box, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto distance = nearestIntersection(rayCast, box, originId);
            return GeometryProbe::Hit{distance, normalAt(box, point(rayCast.ray, distance))};
          },
          [=](const Ray &ray) { return crossings(ray, box); }
      };
    }

  public:
    TEST_METHOD(signedDistanceIsTheCoresLessTheRounding) {
      // the core's half extents are (0.875, 0.375, 0.625)
      const RoundBoxGeometry box(
          Float3(One<Float>(), Half<Float>(), static_cast<Float>(0.75)), static_cast<Float>(0.125)
      );
      assertDistance(-Half<Float>(), signedDistance(box, at(0, 0, 0)), L"the center, below the nearest faces");
      assertDistance(static_cast<Float>(-0.25), signedDistance(box, at(0.2, -0.25, 0.1)), L"inside");
      assertDistance(Zero<Float>(), signedDistance(box, at(-1, 0.1, 0.2)), L"on a face");
      assertDistance(Two<Float>(), signedDistance(box, at(3, 0, 0)), L"before a face");
      const auto onCorner = 0.125 / std::sqrt(3.0);
      assertDistance(
          Zero<Float>(), signedDistance(box, at(0.875 + onCorner, -0.375 - onCorner, 0.625 + onCorner)),
          L"on a rounded corner"
      );
      assertDistance(
          static_cast<Float>(2.875), signedDistance(box, at(-1.875, 2.375, 2.625)), L"beyond a corner of the core"
      );
      assertDistance(
          static_cast<Float>(4.875), signedDistance(box, at(3.875, 0.1, -4.625)), L"beyond an edge of the core"
      );
    }

    TEST_METHOD(signedDistanceIsExact) {
      const auto probe = probeOf(RoundBoxGeometry());
      assertUnitGradient(probe.distance, at(0.2, 0.7, -0.1), L"inside");
      assertUnitGradient(probe.distance, at(2, 0.3, -0.1), L"before a face");
      assertUnitGradient(probe.distance, at(2, -3, 0.2), L"beyond an edge");
      assertUnitGradient(probe.distance, at(-2, 3, 1.5), L"beyond a corner");
    }

    TEST_METHOD(aRayInAFacesPlaneIsInsideTheSameBothWays) {
      const RoundBoxGeometry box(One<Float3>(), static_cast<Float>(0.25));
      const auto spanOf = [&](const Ray &ray) { return crossings(ray, box); };
      for (const auto height : {1.0, -1.0, 0.75, -0.75, 0.5}) {
        assertSameSpanBothWays(spanOf, at(-3, height, 0.2), OneX<Float4>(), L"along two slabs");
        assertSameSpanBothWays(
            spanOf, at(-3, height, 0.2), normalize3(Float4(One<Float>(), Zero<Float>(), Half<Float>(), Zero<Float>())),
            L"along one slab"
        );
      }
      // in the plane of the core's top (a graze of the box's own top hits or misses by its rounding, both ways alike)
      const auto span = spanOf(Ray(at(-3, 0.75, 0.2), OneX<Float4>()));
      Assert::AreEqual(static_cast<Float>(2), x(span), static_cast<Float>(1e-3), L"the whole chord's start");
      Assert::AreEqual(static_cast<Float>(4), y(span), static_cast<Float>(1e-3), L"the whole chord's end");
    }

    TEST_METHOD(matchesItsSignedDistance) {
      const Float4 shapes[] = {
          Float4(One<Float>(), One<Float>(), One<Float>(), static_cast<Float>(0.25)),
          Float4(One<Float>(), Half<Float>(), static_cast<Float>(0.75), static_cast<Float>(0.125)), One<Float4>(),
          Float4(One<Float>(), static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.25)),
          Float4(One<Float>(), One<Float>(), One<Float>(), static_cast<Float>(0.03))
      };
      for (const auto &shape : shapes) {
        assertMatchesSignedDistance(probeOf(RoundBoxGeometry(convert<Float3>(shape), w(shape))));
      }
    }
  };
}
