#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/TriangularPrism.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(TriangularPrismTest) {
  public:
    TEST_METHOD(boundsTouchItsCornersAndSides) {
      const TriangularPrism prism;
      const auto bounding = prism.getBounding();
      Assert::AreEqual(
          std::sqrt(static_cast<Float>(0.75)), x(bounding.maximum), static_cast<Float>(1e-6), L"a corner", LINE_INFO()
      );
      Assert::AreEqual(NegativeOne<Float>(), y(bounding.minimum), L"the bottom", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), z(bounding.minimum), L"a corner at -z", LINE_INFO());
      Assert::AreEqual(Half<Float>(), z(bounding.maximum), L"a side at +z", LINE_INFO());
      Assert::AreEqual(ASizeT{5}, prism.getFaceCount(), L"three sides, top and bottom", LINE_INFO());
    }

    TEST_METHOD(itsSideAtPlusZShowsTheTextureUpright) {
      FacetIntersection hit{};
      const auto origin = Float4(
          static_cast<Float>(0.25) * std::sqrt(static_cast<Float>(3)), Half<Float>(), static_cast<Float>(3),
          One<Float>()
      );
      Assert::AreEqual(
          static_cast<Float>(2.5),
          TriangularPrism().findNearestIntersection(rayCast(origin, -OneZ<Float4>()), nullptr, hit),
          static_cast<Float>(1e-6), L"distance", LINE_INFO()
      );
      assertDirection(OneZ<Float4>(), hit.surfaceNormal, L"normal");
      Assert::AreEqual(
          static_cast<Float>(0.75), x(hit.texCoords), static_cast<Float>(1e-6), L"u towards +x", LINE_INFO()
      );
      Assert::AreEqual(static_cast<Float>(0.75), y(hit.texCoords), static_cast<Float>(1e-6), L"v up", LINE_INFO());
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(TriangularPrism(), [](const double x, const double y, const double z) {
        return std::max({std::abs(y) - 1.0, z - 0.5, std::sqrt(0.75) * std::abs(x) - 0.5 * z - 0.5});
      });
    }
  };
}
