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
      const auto bounding = RoundedCylinder(static_cast<Float>(0.7), static_cast<Float>(0.2)).getBounding();
      Assert::AreEqual(static_cast<Float>(-0.7), x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.7), z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(sideAndCapsAreTheCylinders) {
      const RoundedCylinder cylinder(One<Float>(), static_cast<Float>(0.25));
      FacetIntersection side{};
      Assert::AreEqual(
          Two<Float>(),
          cylinder.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(-3), static_cast<Float>(0.7), Zero<Float>(), One<Float>()), OneX<Float4>()
              ),
              nullptr, side
          ),
          static_cast<Float>(1e-5), L"the side", LINE_INFO()
      );
      assertDirection(-OneX<Float4>(), side.surfaceNormal, L"across the axis");
      Assert::IsTrue(side.node == &cylinder, L"node", LINE_INFO());
      FacetIntersection cap{};
      Assert::AreEqual(
          Two<Float>(),
          cylinder.findNearestIntersection(
              rayCast(Float4(Half<Float>(), static_cast<Float>(-3), Half<Float>(), One<Float>()), OneY<Float4>()),
              nullptr, cap
          ),
          static_cast<Float>(1e-5), L"the bottom", LINE_INFO()
      );
      assertDirection(-OneY<Float4>(), cap.surfaceNormal, L"down");
    }

    TEST_METHOD(theRimIsATorus) {
      const RoundedCylinder cylinder(One<Float>(), static_cast<Float>(0.25));
      const auto diagonal = std::sqrt(Half<Float>());
      FacetIntersection rim{};
      // in the meridian plane under 45 degrees towards the rim's center at (0.75, 0.75)
      const auto distance = cylinder.findNearestIntersection(
          rayCast(
              Float4(static_cast<Float>(3), static_cast<Float>(3), Zero<Float>(), One<Float>()),
              Float4(-diagonal, -diagonal, Zero<Float>(), Zero<Float>())
          ),
          nullptr, rim
      );
      Assert::AreEqual(
          static_cast<Float>(2.25) / diagonal - static_cast<Float>(0.25), distance, static_cast<Float>(1e-5),
          L"distance", LINE_INFO()
      );
      assertDirection(
          Float4(diagonal, diagonal, Zero<Float>(), Zero<Float>()), rim.surfaceNormal, L"from the rim's center"
      );
      // down along the axis, 0.125 beyond the cap's flat part
      Assert::AreEqual(
          static_cast<Float>(2.25) - std::sqrt(static_cast<Float>(0.0625 - 0.015625)),
          nearestDistance(
              cylinder,
              rayCast(
                  Float4(static_cast<Float>(0.875), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>()
              )
          ),
          static_cast<Float>(1e-5), L"along the axis", LINE_INFO()
      );
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const RoundedCylinder cylinder(One<Float>(), static_cast<Float>(0.25));
      const auto center = OneW<Float4>();
      Assert::AreEqual(
          One<Float>(), nearestDistance(cylinder, culledRayCast(center, -OneY<Float4>(), 1)), static_cast<Float>(1e-6),
          L"the bottom", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(cylinder, culledRayCast(center, -OneY<Float4>(), -1)),
          L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(missesPastTheRimBehindAndOutOfReach) {
      const RoundedCylinder cylinder(One<Float>(), Half<Float>());
      const auto diagonal = std::sqrt(Half<Float>());
      // x + y = 1.9: the sharp cylinder's rim is at 2, the round one at 1 + 0.5 sqrt(2) = 1.7071
      const auto pastTheRim = rayCast(
          Float4(static_cast<Float>(2.9), NegativeOne<Float>(), Zero<Float>(), One<Float>()),
          Float4(-diagonal, diagonal, Zero<Float>(), Zero<Float>())
      );
      Assert::AreEqual(static_cast<Float>(100), nearestDistance(cylinder, pastTheRim), L"past the rim", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              cylinder, rayCast(Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()), OneY<Float4>())
          ),
          L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(),
          nearestDistance(
              cylinder,
              rayCast(Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()), -OneY<Float4>(), Half<Float>())
          ),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float2 shapes[] = {
          Float2(One<Float>(), static_cast<Float>(0.25)),
          Float2(One<Float>(), static_cast<Float>(0.02)),
          Half<Float2>(),
          One<Float2>(),
          Float2(static_cast<Float>(0.3), static_cast<Float>(0.25)),
          OneX<Float2>()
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
      const RoundedCylinder cylinder(One<Float>(), static_cast<Float>(0.25));
      FacetIntersection side{};
      cylinder.findNearestIntersection(
          rayCast(Float4(static_cast<Float>(3), Half<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()), nullptr,
          side
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), x(side.texCoords), static_cast<Float>(1e-5), L"side u at +x", LINE_INFO()
      );
      Assert::AreEqual(static_cast<Float>(0.75), y(side.texCoords), static_cast<Float>(1e-5), L"side v", LINE_INFO());
      FacetIntersection top{};
      cylinder.findNearestIntersection(
          rayCast(Float4(Half<Float>(), static_cast<Float>(3), -Half<Float>(), One<Float>()), -OneY<Float4>()), nullptr,
          top
      );
      Assert::AreEqual(static_cast<Float>(0.75), x(top.texCoords), static_cast<Float>(1e-5), L"cap u", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.75), y(top.texCoords), static_cast<Float>(1e-5), L"cap v", LINE_INFO());
    }
  };
}
