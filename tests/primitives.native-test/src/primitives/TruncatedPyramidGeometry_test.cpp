#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <cmath>
#include <vector>

namespace primitives::test {
  TEST_CLASS(TruncatedPyramidGeometryTest) {
    static GeometryProbe probeOf(const TruncatedPyramidGeometry &pyramid) {
      return {
          bounding(pyramid), [=](const Float4 &point) { return signedDistance(pyramid, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto [distance, plane] = nearestIntersection(rayCast, pyramid, originId);
            return GeometryProbe::Hit{distance, zeroW(pyramid.planes[plane])};
          },
          [=](const Ray &ray) { return crossings(ray, pyramid).span; }
      };
    }

    // A box, a frustum, a pyramid, a wedge with its edge along x and one whose rectangle turns from the bottom to the
    // top
    static std::vector<TruncatedPyramidGeometry> shapes() {
      const auto shape = [](const double bottomX, const double bottomZ, const double topX, const double topZ) {
        return TruncatedPyramidGeometry(
            Float2(static_cast<Float>(bottomX), static_cast<Float>(bottomZ)),
            Float2(static_cast<Float>(topX), static_cast<Float>(topZ))
        );
      };
      return {
          TruncatedPyramidGeometry(), shape(1, 0.5, 0.5, 0.25), shape(1, 1, 0, 0), shape(1, 0.7, 0.6, 0),
          shape(0.2, 1, 1, 0.3)
      };
    }

  public:
    TEST_METHOD(signedDistanceIsExactInsideAndBesideAFace) {
      const TruncatedPyramidGeometry box;
      assertDistance(NegativeOne<Float>(), signedDistance(box, at(0, 0, 0)), L"the center");
      assertDistance(static_cast<Float>(-0.25), signedDistance(box, at(0.5, 0.2, -0.75)), L"inside");
      assertDistance(Zero<Float>(), signedDistance(box, at(0.5, -1, 0.3)), L"on the bottom");
      assertDistance(Two<Float>(), signedDistance(box, at(-3, 0.2, 0.3)), L"before a side");

      // the sides lean: half as wide at the top
      const TruncatedPyramidGeometry pyramid(One<Float2>(), Half<Float2>());
      assertDistance(Zero<Float>(), signedDistance(pyramid, at(0.75, 0, 0.1)), L"on a leaning side");
      assertDistance(
          static_cast<Float>(-0.75 / std::sqrt(1.0625)), signedDistance(pyramid, at(0, 0, 0)), L"the center"
      );
      const auto probe = probeOf(pyramid);
      assertUnitGradient(probe.distance, at(0.3, 0.2, -0.1), L"inside");
      assertUnitGradient(probe.distance, at(0.1, 0.2, -3), L"before a side");
    }

    TEST_METHOD(signedDistanceIsABoundBeyondEdgesAndCorners) {
      const TruncatedPyramidGeometry box;
      assertDistance(One<Float>(), signedDistance(box, at(2, 2, 2)), L"a corner's planes, each 1 away");
      assertDistance(Two<Float>(), signedDistance(box, at(-2, 0.1, 3)), L"an edge's farther plane");
      for (const auto &pyramid : shapes()) {
        assertNeverSteeperThanOne(probeOf(pyramid));
      }
    }

    TEST_METHOD(matchesItsSignedDistance) {
      for (const auto &pyramid : shapes()) {
        assertMatchesSignedDistance(probeOf(pyramid));
      }
    }
  };
}
