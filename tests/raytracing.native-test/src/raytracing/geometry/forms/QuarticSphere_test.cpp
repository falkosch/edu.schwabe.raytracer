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
      Assert::AreEqual(NegativeOne<Float>(), max3(bounding.minimum), L"minimum", LINE_INFO());
      Assert::AreEqual(One<Float>(), -max3(-bounding.maximum), L"maximum", LINE_INFO());
      FacetIntersection hit{};
      Assert::AreEqual(
          Two<Float>(),
          sphere.findNearestIntersection(
              rayCast(Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>()),
              nullptr, hit
          ),
          static_cast<Float>(1e-6), L"the top", LINE_INFO()
      );
      assertDirection(OneY<Float4>(), hit.surfaceNormal, L"up");
      Assert::IsTrue(hit.node == &sphere, L"node", LINE_INFO());
    }

    TEST_METHOD(itsCornersAreRound) {
      const QuarticSphere sphere;
      const auto third = std::sqrt(static_cast<Float>(1.0 / 3.0));
      const auto corner = std::pow(static_cast<Float>(1.0 / 3.0), static_cast<Float>(0.25));
      FacetIntersection hit{};
      const auto distance = sphere.findNearestIntersection(
          rayCast(
              Float4(static_cast<Float>(3), static_cast<Float>(-3), static_cast<Float>(3), One<Float>()),
              Float4(-third, third, -third, Zero<Float>())
          ),
          nullptr, hit
      );
      Assert::AreEqual(
          (static_cast<Float>(3) - corner) / third, distance, static_cast<Float>(1e-5), L"distance", LINE_INFO()
      );
      assertDirection(Float4(third, -third, third, Zero<Float>()), hit.surfaceNormal, L"normal");
    }

    TEST_METHOD(itsFacesArch) {
      const QuarticSphere sphere;
      FacetIntersection hit{};
      const auto height = std::pow(One<Float>() - static_cast<Float>(0.0625), static_cast<Float>(0.25));
      Assert::AreEqual(
          static_cast<Float>(3) - height,
          sphere.findNearestIntersection(
              rayCast(Float4(Half<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>()),
              nullptr, hit
          ),
          static_cast<Float>(1e-6), L"distance", LINE_INFO()
      );
      assertDirection(
          normalize3(Float4(static_cast<Float>(0.125), height * height * height, Zero<Float>(), Zero<Float>())),
          hit.surfaceNormal, L"normal"
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), x(hit.texCoords), static_cast<Float>(1e-5), L"the box's u", LINE_INFO()
      );
      Assert::AreEqual(Half<Float>(), y(hit.texCoords), static_cast<Float>(1e-5), L"the box's v", LINE_INFO());
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const QuarticSphere sphere;
      const auto center = OneW<Float4>();
      Assert::AreEqual(
          One<Float>(), nearestDistance(sphere, culledRayCast(center, OneX<Float4>(), 1)), static_cast<Float>(1e-6),
          L"exit", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(sphere, culledRayCast(center, OneX<Float4>(), -1)),
          L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromItsSurfaceMeetsTheOtherSideOnly) {
      const QuarticSphere sphere;
      const auto top = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          Two<Float>(), nearestDistance(sphere, rayCastFrom(sphere, top, -OneY<Float4>())), static_cast<Float>(1e-6),
          L"the bottom", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(sphere, rayCastFrom(sphere, top, OneY<Float4>())), L"away from it",
          LINE_INFO()
      );
    }

    TEST_METHOD(missesBesideBehindAndOutOfReach) {
      const QuarticSphere sphere;
      // beyond a round edge, inside the box
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              sphere, rayCast(
                          Float4(static_cast<Float>(0.9), static_cast<Float>(3), static_cast<Float>(0.9), One<Float>()),
                          -OneY<Float4>()
                      )
          ),
          L"beside", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              sphere,
              rayCast(Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>())
          ),
          L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          OneHalf<Float>(),
          nearestDistance(
              sphere, rayCast(
                          Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>(),
                          OneHalf<Float>()
                      )
          ),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      assertMatchesSignedDistance(QuarticSphere(), distanceFrom);
    }
  };
}
