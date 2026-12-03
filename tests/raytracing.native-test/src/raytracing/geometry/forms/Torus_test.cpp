#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/Torus.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(TorusTest) {
  public:
    TEST_METHOD(boundsAreAsFlatAsTheTube) {
      const auto bounding = Torus(0.2f).getBounding();
      Assert::AreEqual(-1.0f, x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(-0.2f, y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(1.0f, z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(aRayThroughItsPlaneCrossesTheTubeTwice) {
      const Torus torus(0.25f);
      const auto origin = Float4(-3.0f, 0.0f, 0.0f, 1.0f);
      FacetIntersection hit{};
      Assert::AreEqual(
          2.0f, torus.findNearestIntersection(rayCast(origin, OneX<Float4>()), nullptr, hit), 1e-5f, L"the outer rim",
          LINE_INFO()
      );
      assertDirection(-OneX<Float4>(), hit.surfaceNormal, L"outwards");
      Assert::IsTrue(hit.node == &torus, L"node", LINE_INFO());
      // the ray's back faces: out of the near tube into the hole at x = -0.5
      Assert::AreEqual(
          2.5f, torus.findNearestIntersection(culledRayCast(origin, OneX<Float4>(), 1), nullptr, hit), 1e-5f,
          L"into the hole", LINE_INFO()
      );
      assertDirection(OneX<Float4>(), hit.surfaceNormal, L"towards the axis");
      // from the hole on into the far tube and out of it
      const auto center = OneW<Float4>();
      Assert::AreEqual(
          0.5f, nearestDistance(torus, rayCast(center, OneX<Float4>())), 1e-5f, L"out of the hole", LINE_INFO()
      );
      Assert::AreEqual(
          1.0f, nearestDistance(torus, culledRayCast(center, OneX<Float4>(), 1)), 1e-5f, L"out of the torus",
          LINE_INFO()
      );
    }

    TEST_METHOD(aRayAlongTheAxisPassesTheHole) {
      const Torus torus(0.25f);
      Assert::AreEqual(
          100.0f, nearestDistance(torus, rayCast(Float4(0.0f, 3.0f, 0.0f, 1.0f), -OneY<Float4>())), L"the axis",
          LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(torus, rayCast(Float4(0.3f, 3.0f, 0.3f, 1.0f), -OneY<Float4>())), L"beside it",
          LINE_INFO()
      );
      FacetIntersection hit{};
      Assert::AreEqual(
          2.75f, torus.findNearestIntersection(rayCast(Float4(0.0f, 3.0f, 0.75f, 1.0f), -OneY<Float4>()), nullptr, hit),
          1e-5f, L"the tube's top", LINE_INFO()
      );
      assertDirection(OneY<Float4>(), hit.surfaceNormal, L"up");
    }

    TEST_METHOD(grazingRaysAreCutOffAtTheTube) {
      const Torus torus(0.25f);
      Assert::AreEqual(
          2.25f, nearestDistance(torus, rayCast(Float4(-3.0f, 0.24999f, 0.0f, 1.0f), OneX<Float4>())), 5e-3f,
          L"just inside", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(torus, rayCast(Float4(-3.0f, 0.25001f, 0.0f, 1.0f), OneX<Float4>())), L"just outside",
          LINE_INFO()
      );
    }

    TEST_METHOD(missesBehindAndOutOfReach) {
      const Torus torus(0.25f);
      Assert::AreEqual(
          100.0f, nearestDistance(torus, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>())), L"behind",
          LINE_INFO()
      );
      Assert::AreEqual(
          1.5f, nearestDistance(torus, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>(), 1.5f)), L"out of reach",
          LINE_INFO()
      );
      const auto unlimited =
          rayCast(Float4(0.0f, 3.0f, 0.0f, 1.0f), -OneY<Float4>(), std::numeric_limits<Float>::max());
      Assert::AreEqual(
          std::numeric_limits<Float>::max(), nearestDistance(torus, unlimited), L"the hole, unlimited", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromTheTubeMeetsItsOtherSide) {
      const Torus torus(0.25f);
      // from the near inner side across the hole, or through the tube
      const auto inner = Float4(-0.5f, 0.0f, 0.0f, 1.0f);
      Assert::AreEqual(
          1.0f, nearestDistance(torus, rayCastFrom(torus, inner, OneX<Float4>())), 1e-5f, L"across the hole",
          LINE_INFO()
      );
      Assert::AreEqual(
          0.5f, nearestDistance(torus, rayCastFrom(torus, inner, -OneX<Float4>())), 1e-5f, L"through the tube",
          LINE_INFO()
      );
      const auto outer = Float4(1.0f, 0.0f, 0.0f, 1.0f);
      Assert::AreEqual(
          100.0f, nearestDistance(torus, rayCastFrom(torus, outer, OneX<Float4>())), L"away from it", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      for (const auto tubeRadius : {0.25f, 0.1f, 0.02f, 0.4f, 0.5f}) {
        const auto radius = static_cast<double>(tubeRadius);
        assertMatchesSignedDistance(Torus(tubeRadius), [=](const double x, const double y, const double z) {
          return std::hypot(std::hypot(x, z) - (1.0 - radius), y) - radius;
        });
      }
    }

    TEST_METHOD(textureCoordinatesWrapTheAxisAndTheTube) {
      const Torus torus(0.25f);
      FacetIntersection outer{};
      torus.findNearestIntersection(rayCast(Float4(3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>()), nullptr, outer);
      Assert::AreEqual(0.75f, x(outer.texCoords), 1e-5f, L"u at +x", LINE_INFO());
      Assert::AreEqual(0.5f, y(outer.texCoords), 1e-5f, L"v on the outside", LINE_INFO());
      FacetIntersection top{};
      torus.findNearestIntersection(rayCast(Float4(0.0f, 3.0f, -0.75f, 1.0f), -OneY<Float4>()), nullptr, top);
      Assert::AreEqual(0.5f, x(top.texCoords), 1e-5f, L"u at -z", LINE_INFO());
      Assert::AreEqual(0.75f, y(top.texCoords), 1e-5f, L"v on the top", LINE_INFO());
    }
  };
}
