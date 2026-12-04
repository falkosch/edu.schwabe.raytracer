#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/Wedge.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(WedgeTest) {
  public:
    TEST_METHOD(boundsAreTheBoxItIsHalfOf) {
      const Wedge wedge;
      const auto bounding = wedge.getBounding();
      Assert::AreEqual(NegativeOne<Float>(), max3(bounding.minimum), L"minimum", LINE_INFO());
      Assert::AreEqual(One<Float>(), -max3(-bounding.maximum), L"maximum", LINE_INFO());
      Assert::AreEqual(ASizeT{5}, wedge.getFaceCount(), L"faces", LINE_INFO());
    }

    TEST_METHOD(theSlopeFallsTowardsPlusX) {
      const Wedge wedge;
      FacetIntersection hit{};
      const auto half = std::sqrt(Half<Float>());
      Assert::AreEqual(
          static_cast<Float>(3.5),
          wedge.findNearestIntersection(
              rayCast(Float4(Half<Float>(), static_cast<Float>(3), Half<Float>(), One<Float>()), -OneY<Float4>()),
              nullptr, hit
          ),
          static_cast<Float>(1e-6), L"distance", LINE_INFO()
      );
      assertDirection(Float4(half, half, Zero<Float>(), Zero<Float>()), hit.surfaceNormal, L"normal");
      // seen from +x: u towards -z, v up the slope
      Assert::AreEqual(static_cast<Float>(0.25), x(hit.texCoords), static_cast<Float>(1e-6), L"u", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.25), y(hit.texCoords), static_cast<Float>(1e-6), L"v", LINE_INFO());
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(Wedge(), [](const double x, const double y, const double z) {
        return std::max({std::abs(z) - 1.0, -1.0 - x, -1.0 - y, std::sqrt(0.5) * (x + y)});
      });
    }
  };
}
