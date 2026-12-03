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
      Assert::AreEqual(-1.0f, max3(bounding.minimum), L"minimum", LINE_INFO());
      Assert::AreEqual(1.0f, -max3(-bounding.maximum), L"maximum", LINE_INFO());
      Assert::AreEqual(ASizeT{5}, wedge.getFaceCount(), L"faces", LINE_INFO());
    }

    TEST_METHOD(theSlopeFallsTowardsPlusX) {
      const Wedge wedge;
      FacetIntersection hit{};
      const auto half = std::sqrt(0.5f);
      Assert::AreEqual(
          3.5f, wedge.findNearestIntersection(rayCast(Float4(0.5f, 3.0f, 0.5f, 1.0f), -OneY<Float4>()), nullptr, hit),
          1e-6f, L"distance", LINE_INFO()
      );
      assertDirection(Float4(half, half, 0.0f, 0.0f), hit.surfaceNormal, L"normal");
      // seen from +x: u towards -z, v up the slope
      Assert::AreEqual(0.25f, x(hit.texCoords), 1e-6f, L"u", LINE_INFO());
      Assert::AreEqual(0.25f, y(hit.texCoords), 1e-6f, L"v", LINE_INFO());
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(Wedge(), [](const double x, const double y, const double z) {
        return std::max({std::abs(z) - 1.0, -1.0 - x, -1.0 - y, std::sqrt(0.5) * (x + y)});
      });
    }
  };
}
