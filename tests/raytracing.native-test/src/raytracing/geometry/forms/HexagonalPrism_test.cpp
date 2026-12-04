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
      Assert::AreEqual(NegativeOne<Float>(), x(bounding.minimum), L"a corner at -x", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(bounding.maximum), L"the top", LINE_INFO());
      Assert::AreEqual(
          std::sqrt(static_cast<Float>(0.75)), z(bounding.maximum), static_cast<Float>(1e-6), L"a side at +z",
          LINE_INFO()
      );
      Assert::AreEqual(ASizeT{8}, prism.getFaceCount(), L"six sides, top and bottom", LINE_INFO());
    }

    TEST_METHOD(sidesLookAwayFromTheAxis) {
      const HexagonalPrism prism;
      FacetIntersection hit{};
      const auto direction = Float4(-std::sqrt(static_cast<Float>(0.75)), Zero<Float>(), Half<Float>(), Zero<Float>());
      const auto origin = oneW(
          Float4(static_cast<Float>(-3)) * direction
          + Float4(Zero<Float>(), static_cast<Float>(0.4), Zero<Float>(), Zero<Float>())
      );
      const auto distance = prism.findNearestIntersection(rayCast(origin, direction), nullptr, hit);
      Assert::AreEqual(
          static_cast<Float>(3) - std::sqrt(static_cast<Float>(0.75)), distance, static_cast<Float>(1e-6), L"distance",
          LINE_INFO()
      );
      assertDirection(-direction, hit.surfaceNormal, L"normal");
      Assert::IsTrue(hit.node == &prism, L"node", LINE_INFO());
      // the middle of the side, as far up as the ray
      Assert::AreEqual(Half<Float>(), x(hit.texCoords), static_cast<Float>(1e-6), L"u", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.7), y(hit.texCoords), static_cast<Float>(1e-6), L"v", LINE_INFO());
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(HexagonalPrism(), [](const double x, const double y, const double z) {
        const auto half = std::sqrt(0.75);
        return std::max({std::abs(y) - 1.0, std::abs(z) - half, half * std::abs(x) + 0.5 * std::abs(z) - half});
      });
    }
  };
}
