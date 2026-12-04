#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/CappedTorus.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(CappedTorusTest) {
    // The exact signed distance: from the arc between the ends or the nearer end, less the tube's radius
    static double distanceFrom(
        const double tubeRadius, const double halfAngle, const double x, const double y, const double z
    ) {
      const auto majorRadius = 1.0 - tubeRadius;
      const auto fromAxis = std::hypot(x, z);
      if (-z >= fromAxis * std::cos(halfAngle)) {
        return std::hypot(fromAxis - majorRadius, y) - tubeRadius;
      }
      const auto endX = majorRadius * std::sin(halfAngle);
      const auto endZ = -majorRadius * std::cos(halfAngle);
      return std::hypot(std::abs(x) - endX, y, z - endZ) - tubeRadius;
    }

  public:
    TEST_METHOD(boundsEndWithTheArc) {
      const auto half = CappedTorus(static_cast<Float>(0.25), Half<Float>() * Pi<Float>()).getBounding();
      Assert::AreEqual(NegativeOne<Float>(), z(half.minimum), L"a half one: min z", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.25), z(half.maximum), static_cast<Float>(1e-6), L"a half one: max z", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), x(half.maximum), L"a half one: max x", LINE_INFO());
      const auto third = CappedTorus(static_cast<Float>(0.25), Pi<Float>() / static_cast<Float>(6)).getBounding();
      Assert::AreEqual(
          static_cast<Float>(0.625), x(third.maximum), static_cast<Float>(1e-6), L"60 degrees: max x", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.25) - static_cast<Float>(0.75) * std::sqrt(static_cast<Float>(0.75)), z(third.maximum),
          static_cast<Float>(1e-6), L"60 degrees: max z", LINE_INFO()
      );
    }

    TEST_METHOD(isOpenBeyondItsEnds) {
      const CappedTorus half(static_cast<Float>(0.25), Half<Float>() * Pi<Float>());
      Assert::AreEqual(
          static_cast<Float>(2.75),
          nearestDistance(
              half,
              rayCast(
                  Float4(Zero<Float>(), static_cast<Float>(3), static_cast<Float>(-0.75), One<Float>()), -OneY<Float4>()
              )
          ),
          static_cast<Float>(1e-5), L"the arc's middle", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              half,
              rayCast(
                  Float4(Zero<Float>(), static_cast<Float>(3), static_cast<Float>(0.75), One<Float>()), -OneY<Float4>()
              )
          ),
          L"the missing half", LINE_INFO()
      );
    }

    TEST_METHOD(endsAreSpheres) {
      const CappedTorus half(static_cast<Float>(0.25), Half<Float>() * Pi<Float>());
      FacetIntersection hit{};
      // onto the end towards +x, a sphere around (0.75, 0, 0)
      Assert::AreEqual(
          static_cast<Float>(2.75),
          half.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(0.75), Zero<Float>(), static_cast<Float>(3), One<Float>()), -OneZ<Float4>()
              ),
              nullptr, hit
          ),
          static_cast<Float>(1e-5), L"the end's pole", LINE_INFO()
      );
      assertDirection(OneZ<Float4>(), hit.surfaceNormal, L"along the tube");
      Assert::IsTrue(hit.node == &half, L"node", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), x(hit.texCoords), static_cast<Float>(1e-3), L"u at the end towards +x", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromOneEndMeetsTheOther) {
      const CappedTorus half(static_cast<Float>(0.25), Half<Float>() * Pi<Float>());
      const auto inner = Float4(Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          One<Float>(), nearestDistance(half, rayCastFrom(half, inner, -OneX<Float4>())), static_cast<Float>(1e-5),
          L"across", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), nearestDistance(half, rayCastFrom(half, inner, OneX<Float4>())), static_cast<Float>(1e-5),
          L"through the tube", LINE_INFO()
      );
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const CappedTorus half(static_cast<Float>(0.25), Half<Float>() * Pi<Float>());
      const auto origin = Float4(static_cast<Float>(0.75), Zero<Float>(), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          static_cast<Float>(0.25), nearestDistance(half, culledRayCast(origin, OneZ<Float4>(), 1)),
          static_cast<Float>(1e-5), L"out of the end", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(half, culledRayCast(origin, OneZ<Float4>(), -1)),
          L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float2 shapes[] = {
          Float2(static_cast<Float>(0.25), static_cast<Float>(2.3561945)),
          Float2(static_cast<Float>(0.25), One<Float>()), Float2(static_cast<Float>(0.1), static_cast<Float>(3)),
          Float2(static_cast<Float>(0.4), static_cast<Float>(2.9)),
          Float2(static_cast<Float>(0.3), static_cast<Float>(0.2))
      };
      for (const auto &shape : shapes) {
        const auto tubeRadius = static_cast<double>(x(shape));
        const auto halfAngle = static_cast<double>(y(shape));
        assertMatchesSignedDistance(
            CappedTorus(x(shape), y(shape)),
            [=](const double x, const double y, const double z) { return distanceFrom(tubeRadius, halfAngle, x, y, z); }
        );
      }
    }

    TEST_METHOD(textureCoordinatesRunFromEndToEnd) {
      const CappedTorus half(static_cast<Float>(0.25), Half<Float>() * Pi<Float>());
      FacetIntersection middle{};
      half.findNearestIntersection(
          rayCast(Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3), One<Float>()), OneZ<Float4>()), nullptr,
          middle
      );
      Assert::AreEqual(Half<Float>(), x(middle.texCoords), static_cast<Float>(1e-5), L"u halfway", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(middle.texCoords), static_cast<Float>(1e-5), L"v on the outside", LINE_INFO());
      // where the end towards +x begins: the half circle of radius 0.75 and one of the ends' quarter circles of 0.25
      FacetIntersection end{};
      half.findNearestIntersection(
          rayCast(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()), nullptr,
          end
      );
      Assert::AreEqual(
          static_cast<Float>(0.875), x(end.texCoords), static_cast<Float>(1e-5), L"u where the sphere begins",
          LINE_INFO()
      );
    }
  };
}
