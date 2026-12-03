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
      Assert::AreEqual(std::sqrt(0.75f), x(bounding.maximum), 1e-6f, L"a corner", LINE_INFO());
      Assert::AreEqual(-1.0f, y(bounding.minimum), L"the bottom", LINE_INFO());
      Assert::AreEqual(-1.0f, z(bounding.minimum), L"a corner at -z", LINE_INFO());
      Assert::AreEqual(0.5f, z(bounding.maximum), L"a side at +z", LINE_INFO());
      Assert::AreEqual(ASizeT{5}, prism.getFaceCount(), L"three sides, top and bottom", LINE_INFO());
    }

    TEST_METHOD(itsSideAtPlusZShowsTheTextureUpright) {
      FacetIntersection hit{};
      const auto origin = Float4(0.25f * std::sqrt(3.0f), 0.5f, 3.0f, 1.0f);
      Assert::AreEqual(
          2.5f, TriangularPrism().findNearestIntersection(rayCast(origin, -OneZ<Float4>()), nullptr, hit), 1e-6f,
          L"distance", LINE_INFO()
      );
      assertDirection(OneZ<Float4>(), hit.surfaceNormal, L"normal");
      Assert::AreEqual(0.75f, x(hit.texCoords), 1e-6f, L"u towards +x", LINE_INFO());
      Assert::AreEqual(0.75f, y(hit.texCoords), 1e-6f, L"v up", LINE_INFO());
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(TriangularPrism(), [](const double x, const double y, const double z) {
        return std::max({std::abs(y) - 1.0, z - 0.5, std::sqrt(0.75) * std::abs(x) - 0.5 * z - 0.5});
      });
    }
  };
}
