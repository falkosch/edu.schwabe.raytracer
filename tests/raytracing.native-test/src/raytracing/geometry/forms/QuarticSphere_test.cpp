#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/QuarticSphere.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(QuarticSphereTest) {
    // The norm in which its points have the length 1, less that: a lower bound, as its slope is at most 1. Next to the
    // surface per the slope there.
    static double distanceFrom(const double x, const double y, const double z) {
      const auto norm = std::pow(x * x * x * x + y * y * y * y + z * z * z * z, 0.25);
      if (std::abs(norm - 1.0) > 1e-3) {
        return norm - 1.0;
      }
      return (norm - 1.0) * norm * norm * norm / std::hypot(x * x * x, y * y * y, z * z * z);
    }

  public:
    TEST_METHOD(touchesItsBoxInTheMiddleOfEachFace) {
      const QuarticSphere sphere;
      const auto bounding = sphere.getBounding();
      Assert::AreEqual(-1.0f, max3(bounding.minimum), L"minimum", LINE_INFO());
      Assert::AreEqual(1.0f, -max3(-bounding.maximum), L"maximum", LINE_INFO());
      FacetIntersection hit{};
      Assert::AreEqual(
          2.0f, sphere.findNearestIntersection(rayCast(Float4(0.0f, 3.0f, 0.0f, 1.0f), -OneY<Float4>()), nullptr, hit),
          1e-6f, L"the top", LINE_INFO()
      );
      assertDirection(OneY<Float4>(), hit.surfaceNormal, L"up");
      Assert::IsTrue(hit.node == &sphere, L"node", LINE_INFO());
    }

    TEST_METHOD(itsCornersAreRound) {
      const QuarticSphere sphere;
      const auto third = std::sqrt(1.0f / 3.0f);
      const auto corner = std::pow(1.0f / 3.0f, 0.25f);
      FacetIntersection hit{};
      const auto distance = sphere.findNearestIntersection(
          rayCast(Float4(3.0f, -3.0f, 3.0f, 1.0f), Float4(-third, third, -third, 0.0f)), nullptr, hit
      );
      Assert::AreEqual((3.0f - corner) / third, distance, 1e-5f, L"distance", LINE_INFO());
      assertDirection(Float4(third, -third, third, 0.0f), hit.surfaceNormal, L"normal");
    }

    TEST_METHOD(itsFacesArch) {
      const QuarticSphere sphere;
      FacetIntersection hit{};
      const auto height = std::pow(1.0f - 0.0625f, 0.25f);
      Assert::AreEqual(
          3.0f - height,
          sphere.findNearestIntersection(rayCast(Float4(0.5f, 3.0f, 0.0f, 1.0f), -OneY<Float4>()), nullptr, hit), 1e-6f,
          L"distance", LINE_INFO()
      );
      assertDirection(
          normalize3(Float4(0.125f, height * height * height, 0.0f, 0.0f)), hit.surfaceNormal, L"normal"
      );
      Assert::AreEqual(0.75f, x(hit.texCoords), 1e-5f, L"the box's u", LINE_INFO());
      Assert::AreEqual(0.5f, y(hit.texCoords), 1e-5f, L"the box's v", LINE_INFO());
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const QuarticSphere sphere;
      const auto center = OneW<Float4>();
      Assert::AreEqual(
          1.0f, nearestDistance(sphere, culledRayCast(center, OneX<Float4>(), 1)), 1e-6f, L"exit", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(sphere, culledRayCast(center, OneX<Float4>(), -1)), L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromItsSurfaceMeetsTheOtherSideOnly) {
      const QuarticSphere sphere;
      const auto top = Float4(0.0f, 1.0f, 0.0f, 1.0f);
      Assert::AreEqual(
          2.0f, nearestDistance(sphere, rayCastFrom(sphere, top, -OneY<Float4>())), 1e-6f, L"the bottom", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(sphere, rayCastFrom(sphere, top, OneY<Float4>())), L"away from it", LINE_INFO()
      );
    }

    TEST_METHOD(missesBesideBehindAndOutOfReach) {
      const QuarticSphere sphere;
      // beyond a round edge, inside the box
      Assert::AreEqual(
          100.0f, nearestDistance(sphere, rayCast(Float4(0.9f, 3.0f, 0.9f, 1.0f), -OneY<Float4>())), L"beside",
          LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(sphere, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>())), L"behind",
          LINE_INFO()
      );
      Assert::AreEqual(
          1.5f, nearestDistance(sphere, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>(), 1.5f)),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(QuarticSphere(), distanceFrom);
    }
  };
}
