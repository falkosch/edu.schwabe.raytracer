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
      const auto bounding = RoundCone(0.3f, 0.6f).getBounding();
      Assert::AreEqual(-0.6f, x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(-1.0f, y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(1.0f, y(bounding.maximum), L"max y", LINE_INFO());
      Assert::AreEqual(0.6f, z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(aCapsuleIsHitOnItsSideAndItsEnds) {
      const RoundCone capsule(0.5f, 0.5f);
      FacetIntersection side{};
      Assert::AreEqual(
          2.5f,
          capsule.findNearestIntersection(rayCast(Float4(-3.0f, 0.3f, 0.0f, 1.0f), OneX<Float4>()), nullptr, side),
          1e-5f, L"the side", LINE_INFO()
      );
      assertDirection(-OneX<Float4>(), side.surfaceNormal, L"across the axis");
      Assert::IsTrue(side.node == &capsule, L"node", LINE_INFO());
      FacetIntersection end{};
      Assert::AreEqual(
          2.0f, capsule.findNearestIntersection(rayCast(Float4(0.0f, 3.0f, 0.0f, 1.0f), -OneY<Float4>()), nullptr, end),
          1e-5f, L"along the axis", LINE_INFO()
      );
      assertDirection(OneY<Float4>(), end.surfaceNormal, L"up");
      // the upper sphere around y = 0.5, half its radius from the axis
      FacetIntersection shoulder{};
      Assert::AreEqual(
          2.5f - std::sqrt(0.1875f),
          capsule.findNearestIntersection(rayCast(Float4(0.25f, 3.0f, 0.0f, 1.0f), -OneY<Float4>()), nullptr, shoulder),
          1e-5f, L"beside the axis", LINE_INFO()
      );
      assertDirection(Float4(0.5f, std::sqrt(0.75f), 0.0f, 0.0f), shoulder.surfaceNormal, L"from the sphere's center");
    }

    TEST_METHOD(theSidesNormalLeansWithTheRadii) {
      // centers at y = -0.4 and 0.8, 1.2 apart, the radii 0.4 apart: the side's normal leans up by the sine 1 / 3
      FacetIntersection hit{};
      RoundCone(0.6f, 0.2f).findNearestIntersection(
          rayCast(Float4(-3.0f, 0.2f, 0.0f, 1.0f), OneX<Float4>()), nullptr, hit
      );
      assertDirection(Float4(-std::sqrt(8.0f) / 3.0f, 1.0f / 3.0f, 0.0f, 0.0f), hit.surfaceNormal, L"leaning up");
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const RoundCone cone(0.6f, 0.2f);
      const auto center = OneW<Float4>();
      Assert::AreEqual(
          1.0f, nearestDistance(cone, culledRayCast(center, OneY<Float4>(), 1)), 1e-5f, L"the top", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(cone, culledRayCast(center, OneY<Float4>(), -1)), L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(missesBesideBehindAndOutOfReach) {
      const RoundCone capsule(0.5f, 0.5f);
      Assert::AreEqual(
          100.0f, nearestDistance(capsule, rayCast(Float4(0.45f, 3.0f, 0.45f, 1.0f), -OneY<Float4>())),
          L"past the round end", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(capsule, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>())), L"behind",
          LINE_INFO()
      );
      Assert::AreEqual(
          1.0f, nearestDistance(capsule, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>(), 1.0f)),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(grazingRaysAreCutOffAtTheRadius) {
      const RoundCone capsule(0.5f, 0.5f);
      Assert::AreEqual(
          3.0f, nearestDistance(capsule, rayCast(Float4(-3.0f, 0.0f, 0.49999f, 1.0f), OneX<Float4>())), 5e-3f,
          L"just inside", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(capsule, rayCast(Float4(-3.0f, 0.0f, 0.50001f, 1.0f), OneX<Float4>())),
          L"just outside", LINE_INFO()
      );
    }

    TEST_METHOD(aRayAlongTheSideMeetsTheEndsOnly) {
      // 0.1 inside the side of a capsule, along it: the two spheres of radius 0.5 around y = -0.5 and 0.5
      const RoundCone capsule(0.5f, 0.5f);
      const auto origin = Float4(0.4f, -3.0f, 0.0f, 1.0f);
      Assert::AreEqual(
          2.2f, nearestDistance(capsule, rayCast(origin, OneY<Float4>())), 1e-5f, L"the lower end", LINE_INFO()
      );
      Assert::AreEqual(
          3.8f, nearestDistance(capsule, culledRayCast(origin, OneY<Float4>(), 1)), 1e-5f, L"the upper end", LINE_INFO()
      );
    }

    TEST_METHOD(aRadiusOf1IsTheUnitSphere) {
      const RoundCone sphere(1.0f, 0.4f);
      Assert::AreEqual(
          3.0f - std::sqrt(0.75f), nearestDistance(sphere, rayCast(Float4(-3.0f, 0.5f, 0.0f, 1.0f), OneX<Float4>())),
          1e-5f, L"the sphere around the center", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float2 shapes[] = {
          Float2(0.5f, 0.5f), Float2(0.7f, 0.2f), Float2(0.1f, 0.4f), Float2(1.0f, 0.5f), Float2(0.5f, 0.0f)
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
      const RoundCone capsule(0.5f, 0.5f);
      FacetIntersection side{};
      capsule.findNearestIntersection(rayCast(Float4(3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>()), nullptr, side);
      Assert::AreEqual(0.75f, x(side.texCoords), 1e-5f, L"u at +x", LINE_INFO());
      Assert::AreEqual(0.5f, y(side.texCoords), 1e-5f, L"v halfway up", LINE_INFO());
      // where the side ends, at y = 0.5: a quarter circle of radius 0.5 and 1 of the whole, two of them and 1
      FacetIntersection seam{};
      capsule.findNearestIntersection(rayCast(Float4(3.0f, 0.49999f, 0.0f, 1.0f), -OneX<Float4>()), nullptr, seam);
      const auto quarterCircle = 0.25f * Pi<Float>();
      Assert::AreEqual(
          (quarterCircle + 1.0f) / (2.0f * quarterCircle + 1.0f), y(seam.texCoords), 1e-4f,
          L"v where the sphere begins", LINE_INFO()
      );
      FacetIntersection top{};
      capsule.findNearestIntersection(rayCast(Float4(0.0f, 3.0f, 0.0f, 1.0f), -OneY<Float4>()), nullptr, top);
      Assert::AreEqual(1.0f, y(top.texCoords), 1e-5f, L"v at the top", LINE_INFO());
    }
  };
}
