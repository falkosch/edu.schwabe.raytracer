#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/RoundCone.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(RoundConeTest) {
    // The exact signed distance from the hull of the two spheres: from the nearer one, or from the side between them
    static double distanceFrom(const double bottom, const double top, const double x, const double y, const double z) {
      const auto across = std::hypot(x, z);
      const auto up = y - (bottom - 1.0);
      const auto height = 2.0 - bottom - top;
      if (std::abs(bottom - top) >= height) {
        return bottom > top ? std::hypot(across, up) - bottom : std::hypot(across, up - height) - top;
      }
      const auto sine = (bottom - top) / height;
      const auto cosine = std::sqrt(1.0 - sine * sine);
      const auto along = cosine * up - sine * across;
      if (along < 0.0) {
        return std::hypot(across, up) - bottom;
      }
      if (along > cosine * height) {
        return std::hypot(across, up - height) - top;
      }
      return cosine * across + sine * up - bottom;
    }

  public:
    TEST_METHOD(boundsHoldTheLargerRadius) {
      const auto bounding = RoundCone(static_cast<Float>(0.3), static_cast<Float>(0.6)).getBounding();
      Assert::AreEqual(static_cast<Float>(-0.6), x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(bounding.maximum), L"max y", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.6), z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(aCapsuleIsHitOnItsSideAndItsEnds) {
      const RoundCone capsule(Half<Float>(), Half<Float>());
      FacetIntersection side{};
      Assert::AreEqual(
          static_cast<Float>(2.5),
          capsule.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(-3), static_cast<Float>(0.3), Zero<Float>(), One<Float>()), OneX<Float4>()
              ),
              nullptr, side
          ),
          static_cast<Float>(1e-5), L"the side", LINE_INFO()
      );
      assertDirection(-OneX<Float4>(), side.surfaceNormal, L"across the axis");
      Assert::IsTrue(side.node == &capsule, L"node", LINE_INFO());
      FacetIntersection end{};
      Assert::AreEqual(
          Two<Float>(),
          capsule.findNearestIntersection(
              rayCast(Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>()),
              nullptr, end
          ),
          static_cast<Float>(1e-5), L"along the axis", LINE_INFO()
      );
      assertDirection(OneY<Float4>(), end.surfaceNormal, L"up");
      // the upper sphere around y = 0.5, half its radius from the axis
      FacetIntersection shoulder{};
      Assert::AreEqual(
          static_cast<Float>(2.5) - std::sqrt(static_cast<Float>(0.1875)),
          capsule.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(0.25), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>()
              ),
              nullptr, shoulder
          ),
          static_cast<Float>(1e-5), L"beside the axis", LINE_INFO()
      );
      assertDirection(
          Float4(Half<Float>(), std::sqrt(static_cast<Float>(0.75)), Zero<Float>(), Zero<Float>()),
          shoulder.surfaceNormal, L"from the sphere's center"
      );
    }

    TEST_METHOD(theSidesNormalLeansWithTheRadii) {
      // centers at y = -0.4 and 0.8, 1.2 apart, the radii 0.4 apart: the side's normal leans up by the sine 1 / 3
      FacetIntersection hit{};
      RoundCone(static_cast<Float>(0.6), static_cast<Float>(0.2))
          .findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(-3), static_cast<Float>(0.2), Zero<Float>(), One<Float>()), OneX<Float4>()
              ),
              nullptr, hit
          );
      assertDirection(
          Float4(
              -std::sqrt(static_cast<Float>(8)) / static_cast<Float>(3), static_cast<Float>(1.0 / 3.0), Zero<Float>(),
              Zero<Float>()
          ),
          hit.surfaceNormal, L"leaning up"
      );
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const RoundCone cone(static_cast<Float>(0.6), static_cast<Float>(0.2));
      const auto center = OneW<Float4>();
      Assert::AreEqual(
          One<Float>(), nearestDistance(cone, culledRayCast(center, OneY<Float4>(), 1)), static_cast<Float>(1e-5),
          L"the top", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(cone, culledRayCast(center, OneY<Float4>(), -1)),
          L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(missesBesideBehindAndOutOfReach) {
      const RoundCone capsule(Half<Float>(), Half<Float>());
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              capsule,
              rayCast(
                  Float4(static_cast<Float>(0.45), static_cast<Float>(3), static_cast<Float>(0.45), One<Float>()),
                  -OneY<Float4>()
              )
          ),
          L"past the round end", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              capsule,
              rayCast(Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>())
          ),
          L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(),
          nearestDistance(
              capsule, rayCast(
                           Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>(),
                           One<Float>()
                       )
          ),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(grazingRaysAreCutOffAtTheRadius) {
      const RoundCone capsule(Half<Float>(), Half<Float>());
      Assert::AreEqual(
          static_cast<Float>(3),
          nearestDistance(
              capsule, rayCast(
                           Float4(static_cast<Float>(-3), Zero<Float>(), static_cast<Float>(0.49999), One<Float>()),
                           OneX<Float4>()
                       )
          ),
          static_cast<Float>(5e-3), L"just inside", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              capsule, rayCast(
                           Float4(static_cast<Float>(-3), Zero<Float>(), static_cast<Float>(0.50001), One<Float>()),
                           OneX<Float4>()
                       )
          ),
          L"just outside", LINE_INFO()
      );
    }

    TEST_METHOD(aRayAlongTheSideMeetsTheEndsOnly) {
      // 0.1 inside the side of a capsule, along it: the two spheres of radius 0.5 around y = -0.5 and 0.5
      const RoundCone capsule(Half<Float>(), Half<Float>());
      const auto origin = Float4(static_cast<Float>(0.4), static_cast<Float>(-3), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          static_cast<Float>(2.2), nearestDistance(capsule, rayCast(origin, OneY<Float4>())), static_cast<Float>(1e-5),
          L"the lower end", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(3.8), nearestDistance(capsule, culledRayCast(origin, OneY<Float4>(), 1)),
          static_cast<Float>(1e-5), L"the upper end", LINE_INFO()
      );
    }

    TEST_METHOD(aRadiusOf1IsTheUnitSphere) {
      const RoundCone sphere(One<Float>(), static_cast<Float>(0.4));
      Assert::AreEqual(
          static_cast<Float>(3) - std::sqrt(static_cast<Float>(0.75)),
          nearestDistance(
              sphere,
              rayCast(Float4(static_cast<Float>(-3), Half<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>())
          ),
          static_cast<Float>(1e-5), L"the sphere around the center", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float2 shapes[] = {
          Half<Float2>(), Float2(static_cast<Float>(0.7), static_cast<Float>(0.2)),
          Float2(static_cast<Float>(0.1), static_cast<Float>(0.4)), Float2(One<Float>(), Half<Float>()),
          Float2(Half<Float>(), Zero<Float>())
      };
      for (const auto &radii : shapes) {
        const auto bottom = static_cast<double>(x(radii));
        const auto top = static_cast<double>(y(radii));
        assertMatchesSignedDistance(RoundCone(x(radii), y(radii)), [=](const double x, const double y, const double z) {
          return distanceFrom(bottom, top, x, y, z);
        });
      }
    }

    TEST_METHOD(textureCoordinatesRunUpTheMeridian) {
      const RoundCone capsule(Half<Float>(), Half<Float>());
      FacetIntersection side{};
      capsule.findNearestIntersection(
          rayCast(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()), nullptr,
          side
      );
      Assert::AreEqual(static_cast<Float>(0.75), x(side.texCoords), static_cast<Float>(1e-5), L"u at +x", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(side.texCoords), static_cast<Float>(1e-5), L"v halfway up", LINE_INFO());
      // where the side ends, at y = 0.5: a quarter circle of radius 0.5 and 1 of the whole, two of them and 1
      FacetIntersection seam{};
      capsule.findNearestIntersection(
          rayCast(
              Float4(static_cast<Float>(3), static_cast<Float>(0.49999), Zero<Float>(), One<Float>()), -OneX<Float4>()
          ),
          nullptr, seam
      );
      const auto quarterCircle = static_cast<Float>(0.25) * Pi<Float>();
      Assert::AreEqual(
          (quarterCircle + One<Float>()) / (Two<Float>() * quarterCircle + One<Float>()), y(seam.texCoords),
          static_cast<Float>(1e-4), L"v where the sphere begins", LINE_INFO()
      );
      FacetIntersection top{};
      capsule.findNearestIntersection(
          rayCast(Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>()), nullptr,
          top
      );
      Assert::AreEqual(One<Float>(), y(top.texCoords), static_cast<Float>(1e-5), L"v at the top", LINE_INFO());
    }
  };
}
