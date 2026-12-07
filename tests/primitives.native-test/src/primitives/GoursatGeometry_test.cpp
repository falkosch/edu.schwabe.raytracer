#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <cmath>

namespace primitives::test {
  TEST_CLASS(GoursatGeometryTest) {
    static GeometryProbe probeOf(const GoursatGeometry &goursat) {
      return {
          bounding(goursat), [=](const Float4 &point) { return signedDistance(goursat, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto distance = nearestIntersection(rayCast, goursat, originId);
            return GeometryProbe::Hit{distance, normalAt(goursat, point(rayCast.ray, distance))};
          },
          {}, GeometryProbe::Gradient::Direction
      };
    }

  public:
    TEST_METHOD(signedDistanceIsZeroOnTheSurfaceAndNegativeInside) {
      // the quartic sphere: solid, touching its box in the middle of each face
      const GoursatGeometry solid(Zero<Float>());
      assertDistance(Zero<Float>(), signedDistance(solid, at(0, -1, 0)), L"where it touches its box");
      Assert::IsTrue(signedDistance(solid, at(0, 0, 0)) < Zero<Float>(), L"its center", LINE_INFO());
      Assert::IsTrue(signedDistance(solid, at(0.99, 0.99, 0.99)) > Zero<Float>(), L"a corner of its box", LINE_INFO());

      // a frame: hollow, with a hole in each face; its surface crosses the diagonals where 3 (x^2 - h)^2 = (1 - h)^2
      const auto hollowness = static_cast<Float>(0.45);
      const GoursatGeometry frame(hollowness);
      Assert::IsTrue(signedDistance(frame, at(0, 0, 0)) > Zero<Float>(), L"the cavity", LINE_INFO());
      Assert::IsTrue(signedDistance(frame, at(1, 0, 0)) > Zero<Float>(), L"a hole", LINE_INFO());
      Assert::IsTrue(signedDistance(frame, at(0.8, 0.8, 0.8)) < Zero<Float>(), L"in a corner", LINE_INFO());
      for (const auto side : {-1.0, 1.0}) {
        const auto exact = static_cast<double>(hollowness);
        const auto onDiagonal = std::sqrt(exact + side * (1.0 - exact) / std::sqrt(3.0));
        assertDistance(
            Zero<Float>(), signedDistance(frame, at(onDiagonal, -onDiagonal, onDiagonal)), L"on the surface"
        );
      }
    }

    TEST_METHOD(signedDistanceIsABound) {
      // beyond the box at least the box's distance, which is the surface's along an axis from where the solid touches
      // the box
      const GoursatGeometry solid(static_cast<Float>(-0.4));
      assertDistance(Two<Float>(), signedDistance(solid, at(0, 3, 0)), L"along an axis");
      Assert::IsTrue(
          signedDistance(solid, at(3, 4, 0)) >= std::sqrt(static_cast<Float>(13)) - static_cast<Float>(1e-5),
          L"beyond an edge of the box", LINE_INFO()
      );
      // inside no more than the way to the surface along an axis
      const auto depth = -signedDistance(solid, at(0.5, 0, 0));
      Assert::IsTrue(depth > Zero<Float>() && depth <= Half<Float>(), L"inside", LINE_INFO());
      for (const auto hollowness : {-1.0, -0.4, 0.0, 0.2, 0.39, 0.45, 0.487, 0.52, 0.7, 0.9}) {
        assertNeverSteeperThanOne(probeOf(GoursatGeometry(static_cast<Float>(hollowness))));
      }
    }

    TEST_METHOD(matchesItsSignedDistance) {
      for (const auto hollowness : {-1.0, -0.4, 0.0, 0.2, 0.39, 0.45, 0.487, 0.52, 0.7}) {
        assertMatchesSignedDistance(probeOf(GoursatGeometry(static_cast<Float>(hollowness))));
      }
    }
  };
}
