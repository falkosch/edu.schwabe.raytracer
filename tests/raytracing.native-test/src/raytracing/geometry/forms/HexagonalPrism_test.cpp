#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/HexagonalPrism.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(HexagonalPrismTest) {
  public:
    TEST_METHOD(boundsTouchItsCornersAndSides) {
      const HexagonalPrism prism;
      const auto bounding = prism.getBounding();
      Assert::AreEqual(-1.0f, x(bounding.minimum), L"a corner at -x", LINE_INFO());
      Assert::AreEqual(1.0f, y(bounding.maximum), L"the top", LINE_INFO());
      Assert::AreEqual(std::sqrt(0.75f), z(bounding.maximum), 1e-6f, L"a side at +z", LINE_INFO());
      Assert::AreEqual(ASizeT{8}, prism.getFaceCount(), L"six sides, top and bottom", LINE_INFO());
    }

    TEST_METHOD(sidesLookAwayFromTheAxis) {
      const HexagonalPrism prism;
      FacetIntersection hit{};
      const auto direction = Float4(-std::sqrt(0.75f), 0.0f, 0.5f, 0.0f);
      const auto origin = oneW(Float4(-3.0f) * direction + Float4(0.0f, 0.4f, 0.0f, 0.0f));
      const auto distance = prism.findNearestIntersection(rayCast(origin, direction), nullptr, hit);
      Assert::AreEqual(3.0f - std::sqrt(0.75f), distance, 1e-6f, L"distance", LINE_INFO());
      assertDirection(-direction, hit.surfaceNormal, L"normal");
      Assert::IsTrue(hit.node == &prism, L"node", LINE_INFO());
      // the middle of the side, as far up as the ray
      Assert::AreEqual(0.5f, x(hit.texCoords), 1e-6f, L"u", LINE_INFO());
      Assert::AreEqual(0.7f, y(hit.texCoords), 1e-6f, L"v", LINE_INFO());
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(HexagonalPrism(), [](const double x, const double y, const double z) {
        const auto half = std::sqrt(0.75);
        return std::max({std::abs(y) - 1.0, std::abs(z) - half, half * std::abs(x) + 0.5 * std::abs(z) - half});
      });
    }
  };
}
