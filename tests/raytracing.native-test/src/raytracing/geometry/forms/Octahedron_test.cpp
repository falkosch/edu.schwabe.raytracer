#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/Octahedron.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(OctahedronTest) {
  public:
    TEST_METHOD(cornersAreOnTheAxes) {
      const Octahedron octahedron;
      const auto bounding = octahedron.getBounding();
      Assert::AreEqual(NegativeOne<Float>(), max3(bounding.minimum), L"minimum", LINE_INFO());
      Assert::AreEqual(One<Float>(), -max3(-bounding.maximum), L"maximum", LINE_INFO());
      Assert::AreEqual(ASizeT{8}, octahedron.getFaceCount(), L"faces", LINE_INFO());
    }

    TEST_METHOD(facesLookAlongTheDiagonals) {
      const Octahedron octahedron;
      const auto third = std::sqrt(static_cast<Float>(1.0 / 3.0));
      for (auto octant = 0; octant < 8; ++octant) {
        const auto outwards = Float4(
            octant & 1 ? third : -third, octant & 2 ? third : -third, octant & 4 ? third : -third, Zero<Float>()
        );
        FacetIntersection hit{};
        Assert::AreEqual(
            static_cast<Float>(3) - third,
            octahedron.findNearestIntersection(
                rayCast(oneW(Float4(static_cast<Float>(3)) * outwards), -outwards), nullptr, hit
            ),
            static_cast<Float>(1e-6), L"distance", LINE_INFO()
        );
        assertDirection(outwards, hit.surfaceNormal, L"normal");
        // the triangle's center: halfway across, a third of the way up or down
        Assert::AreEqual(Half<Float>(), x(hit.texCoords), static_cast<Float>(1e-6), L"u", LINE_INFO());
        Assert::AreEqual(
            octant & 2 ? static_cast<Float>(1.0 / 3.0) : static_cast<Float>(2.0 / 3.0), y(hit.texCoords),
            static_cast<Float>(1e-6), L"v", LINE_INFO()
        );
      }
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(Octahedron(), [](const double x, const double y, const double z) {
        return (std::abs(x) + std::abs(y) + std::abs(z) - 1.0) * std::sqrt(1.0 / 3.0);
      });
    }
  };
}
