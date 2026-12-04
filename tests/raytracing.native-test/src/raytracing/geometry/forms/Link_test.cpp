#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/Link.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(LinkTest) {
    // The exact signed distance: from the stadium, less the tube's radius
    static double
    distanceFrom(const double halfWidth, const double tubeRadius, const double x, const double y, const double z) {
      const auto beyond = std::max(std::abs(x) - (1.0 - halfWidth), 0.0);
      return std::hypot(std::hypot(beyond, z) - (halfWidth - tubeRadius), y) - tubeRadius;
    }

  public:
    TEST_METHOD(boundsAreItsWidthAndTube) {
      const auto bounding = Link(Half<Float>(), static_cast<Float>(0.15)).getBounding();
      Assert::AreEqual(NegativeOne<Float>(), x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(-0.15), y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(Half<Float>(), z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(straightPartsAreCylindersAndEndsTori) {
      const Link link(Half<Float>(), static_cast<Float>(0.125));
      FacetIntersection straight{};
      Assert::AreEqual(
          static_cast<Float>(2.5),
          link.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(0.3), Zero<Float>(), static_cast<Float>(3), One<Float>()), -OneZ<Float4>()
              ),
              nullptr, straight
          ),
          static_cast<Float>(1e-5), L"a straight part", LINE_INFO()
      );
      assertDirection(OneZ<Float4>(), straight.surfaceNormal, L"across it");
      Assert::IsTrue(straight.node == &link, L"node", LINE_INFO());
      FacetIntersection end{};
      Assert::AreEqual(
          Two<Float>(),
          link.findNearestIntersection(
              rayCast(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()),
              nullptr, end
          ),
          static_cast<Float>(1e-5), L"an end", LINE_INFO()
      );
      assertDirection(OneX<Float4>(), end.surfaceNormal, L"outwards");
    }

    TEST_METHOD(raysPassItsHole) {
      const Link link(Half<Float>(), static_cast<Float>(0.125));
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              link, rayCast(
                        Float4(static_cast<Float>(0.6), static_cast<Float>(3), static_cast<Float>(0.1), One<Float>()),
                        -OneY<Float4>()
                    )
          ),
          L"through it", LINE_INFO()
      );
      Assert::AreEqual(
          OneHalf<Float>(),
          nearestDistance(
              link,
              rayCast(Float4(static_cast<Float>(-0.75), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>())
          ),
          static_cast<Float>(1e-5), L"along it, from end to end", LINE_INFO()
      );
    }

    TEST_METHOD(aRayInsideAStraightPartLeavesThroughTheEnd) {
      const Link link(Half<Float>(), static_cast<Float>(0.125));
      // out of the torus around x = 0.5, through its outer circle of radius 0.5 at z = 0.375
      const auto inside = culledRayCast(
          Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(0.375), One<Float>()), OneX<Float4>(), 1
      );
      Assert::AreEqual(
          Half<Float>() + std::sqrt(static_cast<Float>(0.25 - 0.140625)),
          nearestDistance(link, inside), static_cast<Float>(1e-5), L"exit", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromTheTubeMeetsItsOtherSide) {
      const Link link(Half<Float>(), static_cast<Float>(0.125));
      const auto inner = Float4(static_cast<Float>(0.2), Zero<Float>(), static_cast<Float>(-0.25), One<Float>());
      Assert::AreEqual(
          Half<Float>(), nearestDistance(link, rayCastFrom(link, inner, OneZ<Float4>())), static_cast<Float>(1e-5),
          L"across the hole", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.25), nearestDistance(link, rayCastFrom(link, inner, -OneZ<Float4>())),
          static_cast<Float>(1e-5), L"through the tube", LINE_INFO()
      );
    }

    TEST_METHOD(aHalfWidthOf1IsATorus) {
      Assert::AreEqual(
          Two<Float>(),
          nearestDistance(
              Link(One<Float>(), static_cast<Float>(0.25)),
              rayCast(Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(3), One<Float>()), -OneZ<Float4>())
          ),
          static_cast<Float>(1e-5), L"where the halves meet", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float2 shapes[] = {
          Float2(Half<Float>(), static_cast<Float>(0.15)), Float2(static_cast<Float>(0.3), static_cast<Float>(0.05)),
          Float2(One<Float>(), static_cast<Float>(0.25)), Float2(static_cast<Float>(0.9), static_cast<Float>(0.4)),
          Float2(Half<Float>(), static_cast<Float>(0.02))
      };
      for (const auto &shape : shapes) {
        const auto halfWidth = static_cast<double>(x(shape));
        const auto tubeRadius = static_cast<double>(y(shape));
        assertMatchesSignedDistance(
            Link(x(shape), y(shape)),
            [=](const double x, const double y, const double z) { return distanceFrom(halfWidth, tubeRadius, x, y, z); }
        );
      }
    }

    TEST_METHOD(textureCoordinatesRunAlongTheTube) {
      const Link link(Half<Float>(), static_cast<Float>(0.125));
      const auto uAt = [&](const Float4 &origin, const Float4 &direction) {
        FacetIntersection hit{};
        link.findNearestIntersection(rayCast(origin, direction), nullptr, hit);
        return x(hit.texCoords);
      };
      // all the way: two half circles of radius 0.375 and two straight parts of length 1
      const auto whole = static_cast<Float>(0.75) * Pi<Float>() + Two<Float>();
      Assert::AreEqual(
          Half<Float>(),
          uAt(Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3), One<Float>()), OneZ<Float4>()),
          static_cast<Float>(1e-5), L"at -z", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>() + static_cast<Float>(0.25) / whole,
          uAt(Float4(static_cast<Float>(0.25), Zero<Float>(), static_cast<Float>(-3), One<Float>()), OneZ<Float4>()),
          static_cast<Float>(1e-5), L"on towards +x", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.75),
          uAt(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()),
          static_cast<Float>(1e-5), L"at +x", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>() - static_cast<Float>(0.25) / whole,
          uAt(Float4(static_cast<Float>(0.25), Zero<Float>(), static_cast<Float>(3), One<Float>()), -OneZ<Float4>()),
          static_cast<Float>(1e-5), L"at +z, before the seam", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.25) / whole,
          uAt(Float4(static_cast<Float>(-0.25), Zero<Float>(), static_cast<Float>(3), One<Float>()), -OneZ<Float4>()),
          static_cast<Float>(1e-5), L"at +z, after the seam", LINE_INFO()
      );
    }
  };
}
