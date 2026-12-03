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
      const auto half = CappedTorus(0.25f, 0.5f * Pi<Float>()).getBounding();
      Assert::AreEqual(-1.0f, z(half.minimum), L"a half one: min z", LINE_INFO());
      Assert::AreEqual(0.25f, z(half.maximum), 1e-6f, L"a half one: max z", LINE_INFO());
      Assert::AreEqual(1.0f, x(half.maximum), L"a half one: max x", LINE_INFO());
      const auto third = CappedTorus(0.25f, Pi<Float>() / 6.0f).getBounding();
      Assert::AreEqual(0.625f, x(third.maximum), 1e-6f, L"60 degrees: max x", LINE_INFO());
      Assert::AreEqual(0.25f - 0.75f * std::sqrt(0.75f), z(third.maximum), 1e-6f, L"60 degrees: max z", LINE_INFO());
    }

    TEST_METHOD(isOpenBeyondItsEnds) {
      const CappedTorus half(0.25f, 0.5f * Pi<Float>());
      Assert::AreEqual(
          2.75f, nearestDistance(half, rayCast(Float4(0.0f, 3.0f, -0.75f, 1.0f), -OneY<Float4>())), 1e-5f,
          L"the arc's middle", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(half, rayCast(Float4(0.0f, 3.0f, 0.75f, 1.0f), -OneY<Float4>())),
          L"the missing half", LINE_INFO()
      );
    }

    TEST_METHOD(endsAreSpheres) {
      const CappedTorus half(0.25f, 0.5f * Pi<Float>());
      FacetIntersection hit{};
      // onto the end towards +x, a sphere around (0.75, 0, 0)
      Assert::AreEqual(
          2.75f, half.findNearestIntersection(rayCast(Float4(0.75f, 0.0f, 3.0f, 1.0f), -OneZ<Float4>()), nullptr, hit),
          1e-5f, L"the end's pole", LINE_INFO()
      );
      assertDirection(OneZ<Float4>(), hit.surfaceNormal, L"along the tube");
      Assert::IsTrue(hit.node == &half, L"node", LINE_INFO());
      Assert::AreEqual(1.0f, x(hit.texCoords), 1e-3f, L"u at the end towards +x", LINE_INFO());
    }

    TEST_METHOD(aRayFromOneEndMeetsTheOther) {
      const CappedTorus half(0.25f, 0.5f * Pi<Float>());
      const auto inner = Float4(0.5f, 0.0f, 0.0f, 1.0f);
      Assert::AreEqual(
          1.0f, nearestDistance(half, rayCastFrom(half, inner, -OneX<Float4>())), 1e-5f, L"across", LINE_INFO()
      );
      Assert::AreEqual(
          0.5f, nearestDistance(half, rayCastFrom(half, inner, OneX<Float4>())), 1e-5f, L"through the tube",
          LINE_INFO()
      );
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const CappedTorus half(0.25f, 0.5f * Pi<Float>());
      const auto origin = Float4(0.75f, 0.0f, 0.0f, 1.0f);
      Assert::AreEqual(
          0.25f, nearestDistance(half, culledRayCast(origin, OneZ<Float4>(), 1)), 1e-5f, L"out of the end", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(half, culledRayCast(origin, OneZ<Float4>(), -1)), L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float2 shapes[] = {
          Float2(0.25f, 2.3561945f), Float2(0.25f, 1.0f), Float2(0.1f, 3.0f), Float2(0.4f, 2.9f), Float2(0.3f, 0.2f)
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
      const CappedTorus half(0.25f, 0.5f * Pi<Float>());
      FacetIntersection middle{};
      half.findNearestIntersection(rayCast(Float4(0.0f, 0.0f, -3.0f, 1.0f), OneZ<Float4>()), nullptr, middle);
      Assert::AreEqual(0.5f, x(middle.texCoords), 1e-5f, L"u halfway", LINE_INFO());
      Assert::AreEqual(0.5f, y(middle.texCoords), 1e-5f, L"v on the outside", LINE_INFO());
      // where the end towards +x begins: the half circle of radius 0.75 and one of the ends' quarter circles of 0.25
      FacetIntersection end{};
      half.findNearestIntersection(rayCast(Float4(3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>()), nullptr, end);
      Assert::AreEqual(0.875f, x(end.texCoords), 1e-5f, L"u where the sphere begins", LINE_INFO());
    }
  };
}
