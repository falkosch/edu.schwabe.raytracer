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
      Assert::AreEqual(-1.0f, max3(bounding.minimum), L"minimum", LINE_INFO());
      Assert::AreEqual(1.0f, -max3(-bounding.maximum), L"maximum", LINE_INFO());
      Assert::AreEqual(ASizeT{8}, octahedron.getFaceCount(), L"faces", LINE_INFO());
    }

    TEST_METHOD(facesLookAlongTheDiagonals) {
      const Octahedron octahedron;
      const auto third = std::sqrt(1.0f / 3.0f);
      for (auto octant = 0; octant < 8; ++octant) {
        const auto outwards =
            Float4(octant & 1 ? third : -third, octant & 2 ? third : -third, octant & 4 ? third : -third, 0.0f);
        FacetIntersection hit{};
        Assert::AreEqual(
            3.0f - third,
            octahedron.findNearestIntersection(rayCast(oneW(Float4(3.0f) * outwards), -outwards), nullptr, hit), 1e-6f,
            L"distance", LINE_INFO()
        );
        assertDirection(outwards, hit.surfaceNormal, L"normal");
        // the triangle's center: halfway across, a third of the way up or down
        Assert::AreEqual(0.5f, x(hit.texCoords), 1e-6f, L"u", LINE_INFO());
        Assert::AreEqual(octant & 2 ? 1.0f / 3.0f : 2.0f / 3.0f, y(hit.texCoords), 1e-6f, L"v", LINE_INFO());
      }
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(Octahedron(), [](const double x, const double y, const double z) {
        return (std::abs(x) + std::abs(y) + std::abs(z) - 1.0) * std::sqrt(1.0 / 3.0);
      });
    }
  };
}
