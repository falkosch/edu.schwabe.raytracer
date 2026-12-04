#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/Torus.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(TorusTest) {
  public:
    TEST_METHOD(boundsAreAsFlatAsTheTube) {
      const auto bounding = Torus(static_cast<Float>(0.2)).getBounding();
      Assert::AreEqual(NegativeOne<Float>(), x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(-0.2), y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(aRayThroughItsPlaneCrossesTheTubeTwice) {
      const Torus torus(static_cast<Float>(0.25));
      const auto origin = Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>());
      FacetIntersection hit{};
      Assert::AreEqual(
          Two<Float>(), torus.findNearestIntersection(rayCast(origin, OneX<Float4>()), nullptr, hit),
          static_cast<Float>(1e-5), L"the outer rim", LINE_INFO()
      );
      assertDirection(-OneX<Float4>(), hit.surfaceNormal, L"outwards");
      Assert::IsTrue(hit.node == &torus, L"node", LINE_INFO());
      // the ray's back faces: out of the near tube into the hole at x = -0.5
      Assert::AreEqual(
          static_cast<Float>(2.5),
          torus.findNearestIntersection(culledRayCast(origin, OneX<Float4>(), 1), nullptr, hit),
          static_cast<Float>(1e-5), L"into the hole", LINE_INFO()
      );
      assertDirection(OneX<Float4>(), hit.surfaceNormal, L"towards the axis");
      // from the hole on into the far tube and out of it
      const auto center = OneW<Float4>();
      Assert::AreEqual(
          Half<Float>(), nearestDistance(torus, rayCast(center, OneX<Float4>())), static_cast<Float>(1e-5),
          L"out of the hole", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), nearestDistance(torus, culledRayCast(center, OneX<Float4>(), 1)), static_cast<Float>(1e-5),
          L"out of the torus", LINE_INFO()
      );
    }

    TEST_METHOD(aRayAlongTheAxisPassesTheHole) {
      const Torus torus(static_cast<Float>(0.25));
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              torus, rayCast(Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>())
          ),
          L"the axis", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              torus, rayCast(
                         Float4(static_cast<Float>(0.3), static_cast<Float>(3), static_cast<Float>(0.3), One<Float>()),
                         -OneY<Float4>()
                     )
          ),
          L"beside it", LINE_INFO()
      );
      FacetIntersection hit{};
      Assert::AreEqual(
          static_cast<Float>(2.75),
          torus.findNearestIntersection(
              rayCast(
                  Float4(Zero<Float>(), static_cast<Float>(3), static_cast<Float>(0.75), One<Float>()), -OneY<Float4>()
              ),
              nullptr, hit
          ),
          static_cast<Float>(1e-5), L"the tube's top", LINE_INFO()
      );
      assertDirection(OneY<Float4>(), hit.surfaceNormal, L"up");
    }

    TEST_METHOD(grazingRaysAreCutOffAtTheTube) {
      const Torus torus(static_cast<Float>(0.25));
      Assert::AreEqual(
          static_cast<Float>(2.25),
          nearestDistance(
              torus, rayCast(
                         Float4(static_cast<Float>(-3), static_cast<Float>(0.24999), Zero<Float>(), One<Float>()),
                         OneX<Float4>()
                     )
          ),
          static_cast<Float>(5e-3), L"just inside", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              torus, rayCast(
                         Float4(static_cast<Float>(-3), static_cast<Float>(0.25001), Zero<Float>(), One<Float>()),
                         OneX<Float4>()
                     )
          ),
          L"just outside", LINE_INFO()
      );
    }

    TEST_METHOD(missesBehindAndOutOfReach) {
      const Torus torus(static_cast<Float>(0.25));
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              torus,
              rayCast(Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>())
          ),
          L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          OneHalf<Float>(),
          nearestDistance(
              torus, rayCast(
                         Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>(),
                         OneHalf<Float>()
                     )
          ),
          L"out of reach", LINE_INFO()
      );
      const auto unlimited = rayCast(
          Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>(),
          std::numeric_limits<Float>::max()
      );
      Assert::AreEqual(
          std::numeric_limits<Float>::max(), nearestDistance(torus, unlimited), L"the hole, unlimited", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromTheTubeMeetsItsOtherSide) {
      const Torus torus(static_cast<Float>(0.25));
      // from the near inner side across the hole, or through the tube
      const auto inner = Float4(-Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          One<Float>(), nearestDistance(torus, rayCastFrom(torus, inner, OneX<Float4>())), static_cast<Float>(1e-5),
          L"across the hole", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), nearestDistance(torus, rayCastFrom(torus, inner, -OneX<Float4>())), static_cast<Float>(1e-5),
          L"through the tube", LINE_INFO()
      );
      const auto outer = Float4(One<Float>(), Zero<Float>(), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(torus, rayCastFrom(torus, outer, OneX<Float4>())), L"away from it",
          LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      for (const auto tubeRadius : floatArray({0.25, 0.1, 0.02, 0.4, 0.5})) {
        const auto radius = static_cast<double>(tubeRadius);
        assertMatchesSignedDistance(Torus(tubeRadius), [=](const double x, const double y, const double z) {
          return std::hypot(std::hypot(x, z) - (1.0 - radius), y) - radius;
        });
      }
    }

    TEST_METHOD(textureCoordinatesWrapTheAxisAndTheTube) {
      const Torus torus(static_cast<Float>(0.25));
      FacetIntersection outer{};
      torus.findNearestIntersection(
          rayCast(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()), nullptr,
          outer
      );
      Assert::AreEqual(static_cast<Float>(0.75), x(outer.texCoords), static_cast<Float>(1e-5), L"u at +x", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(outer.texCoords), static_cast<Float>(1e-5), L"v on the outside", LINE_INFO());
      FacetIntersection top{};
      torus.findNearestIntersection(
          rayCast(
              Float4(Zero<Float>(), static_cast<Float>(3), static_cast<Float>(-0.75), One<Float>()), -OneY<Float4>()
          ),
          nullptr, top
      );
      Assert::AreEqual(Half<Float>(), x(top.texCoords), static_cast<Float>(1e-5), L"u at -z", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.75), y(top.texCoords), static_cast<Float>(1e-5), L"v on the top", LINE_INFO()
      );
    }
  };
}
