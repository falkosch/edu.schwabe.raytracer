#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/RoundedCylinder.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(RoundedCylinderTest) {
    // The exact signed distance: from the core, less the rounding
    static double
    distanceFrom(const double radius, const double rounding, const double x, const double y, const double z) {
      const auto across = std::hypot(x, z) - radius + rounding;
      const auto along = std::abs(y) - 1.0 + rounding;
      return std::hypot(std::max(across, 0.0), std::max(along, 0.0)) + std::min(std::max(across, along), 0.0)
          - rounding;
    }

  public:
    TEST_METHOD(boundsAreTheCylinders) {
      const auto bounding = RoundedCylinder(0.7f, 0.2f).getBounding();
      Assert::AreEqual(-0.7f, x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(-1.0f, y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(0.7f, z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(sideAndCapsAreTheCylinders) {
      const RoundedCylinder cylinder(1.0f, 0.25f);
      FacetIntersection side{};
      Assert::AreEqual(
          2.0f,
          cylinder.findNearestIntersection(rayCast(Float4(-3.0f, 0.7f, 0.0f, 1.0f), OneX<Float4>()), nullptr, side),
          1e-5f, L"the side", LINE_INFO()
      );
      assertDirection(-OneX<Float4>(), side.surfaceNormal, L"across the axis");
      Assert::IsTrue(side.node == &cylinder, L"node", LINE_INFO());
      FacetIntersection cap{};
      Assert::AreEqual(
          2.0f,
          cylinder.findNearestIntersection(rayCast(Float4(0.5f, -3.0f, 0.5f, 1.0f), OneY<Float4>()), nullptr, cap),
          1e-5f, L"the bottom", LINE_INFO()
      );
      assertDirection(-OneY<Float4>(), cap.surfaceNormal, L"down");
    }

    TEST_METHOD(theRimIsATorus) {
      const RoundedCylinder cylinder(1.0f, 0.25f);
      const auto diagonal = std::sqrt(0.5f);
      FacetIntersection rim{};
      // in the meridian plane under 45 degrees towards the rim's center at (0.75, 0.75)
      const auto distance = cylinder.findNearestIntersection(
          rayCast(Float4(3.0f, 3.0f, 0.0f, 1.0f), Float4(-diagonal, -diagonal, 0.0f, 0.0f)), nullptr, rim
      );
      Assert::AreEqual(2.25f / diagonal - 0.25f, distance, 1e-5f, L"distance", LINE_INFO());
      assertDirection(Float4(diagonal, diagonal, 0.0f, 0.0f), rim.surfaceNormal, L"from the rim's center");
      // down along the axis, 0.125 beyond the cap's flat part
      Assert::AreEqual(
          2.25f - std::sqrt(0.0625f - 0.015625f),
          nearestDistance(cylinder, rayCast(Float4(0.875f, 3.0f, 0.0f, 1.0f), -OneY<Float4>())), 1e-5f,
          L"along the axis", LINE_INFO()
      );
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const RoundedCylinder cylinder(1.0f, 0.25f);
      const auto center = OneW<Float4>();
      Assert::AreEqual(
          1.0f, nearestDistance(cylinder, culledRayCast(center, -OneY<Float4>(), 1)), 1e-6f, L"the bottom", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(cylinder, culledRayCast(center, -OneY<Float4>(), -1)), L"back faces culled",
          LINE_INFO()
      );
    }

    TEST_METHOD(missesPastTheRimBehindAndOutOfReach) {
      const RoundedCylinder cylinder(1.0f, 0.5f);
      const auto diagonal = std::sqrt(0.5f);
      // x + y = 1.9: the sharp cylinder's rim is at 2, the round one at 1 + 0.5 sqrt(2) = 1.7071
      const auto pastTheRim = rayCast(Float4(2.9f, -1.0f, 0.0f, 1.0f), Float4(-diagonal, diagonal, 0.0f, 0.0f));
      Assert::AreEqual(100.0f, nearestDistance(cylinder, pastTheRim), L"past the rim", LINE_INFO());
      Assert::AreEqual(
          100.0f, nearestDistance(cylinder, rayCast(Float4(0.0f, 2.0f, 0.0f, 1.0f), OneY<Float4>())), L"behind",
          LINE_INFO()
      );
      Assert::AreEqual(
          0.5f, nearestDistance(cylinder, rayCast(Float4(0.0f, 2.0f, 0.0f, 1.0f), -OneY<Float4>(), 0.5f)),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float2 shapes[] = {
          Float2(1.0f, 0.25f), Float2(1.0f, 0.02f), Float2(0.5f, 0.5f), Float2(1.0f, 1.0f), Float2(0.3f, 0.25f),
          Float2(1.0f, 0.0f)
      };
      for (const auto &shape : shapes) {
        const RoundedCylinder cylinder(x(shape), y(shape));
        const auto radius = static_cast<double>(cylinder.radius);
        const auto rounding = static_cast<double>(cylinder.rounding);
        assertMatchesSignedDistance(cylinder, [=](const double x, const double y, const double z) {
          return distanceFrom(radius, rounding, x, y, z);
        });
      }
    }

    TEST_METHOD(textureCoordinatesAreTheCappedCones) {
      const RoundedCylinder cylinder(1.0f, 0.25f);
      FacetIntersection side{};
      cylinder.findNearestIntersection(rayCast(Float4(3.0f, 0.5f, 0.0f, 1.0f), -OneX<Float4>()), nullptr, side);
      Assert::AreEqual(0.75f, x(side.texCoords), 1e-5f, L"side u at +x", LINE_INFO());
      Assert::AreEqual(0.75f, y(side.texCoords), 1e-5f, L"side v", LINE_INFO());
      FacetIntersection top{};
      cylinder.findNearestIntersection(rayCast(Float4(0.5f, 3.0f, -0.5f, 1.0f), -OneY<Float4>()), nullptr, top);
      Assert::AreEqual(0.75f, x(top.texCoords), 1e-5f, L"cap u", LINE_INFO());
      Assert::AreEqual(0.75f, y(top.texCoords), 1e-5f, L"cap v", LINE_INFO());
    }
  };
}
