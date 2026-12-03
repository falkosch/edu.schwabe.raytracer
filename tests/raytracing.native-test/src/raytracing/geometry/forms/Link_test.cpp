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
      const auto bounding = Link(0.5f, 0.15f).getBounding();
      Assert::AreEqual(-1.0f, x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(-0.15f, y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(0.5f, z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(straightPartsAreCylindersAndEndsTori) {
      const Link link(0.5f, 0.125f);
      FacetIntersection straight{};
      Assert::AreEqual(
          2.5f,
          link.findNearestIntersection(rayCast(Float4(0.3f, 0.0f, 3.0f, 1.0f), -OneZ<Float4>()), nullptr, straight),
          1e-5f, L"a straight part", LINE_INFO()
      );
      assertDirection(OneZ<Float4>(), straight.surfaceNormal, L"across it");
      Assert::IsTrue(straight.node == &link, L"node", LINE_INFO());
      FacetIntersection end{};
      Assert::AreEqual(
          2.0f, link.findNearestIntersection(rayCast(Float4(3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>()), nullptr, end),
          1e-5f, L"an end", LINE_INFO()
      );
      assertDirection(OneX<Float4>(), end.surfaceNormal, L"outwards");
    }

    TEST_METHOD(raysPassItsHole) {
      const Link link(0.5f, 0.125f);
      Assert::AreEqual(
          100.0f, nearestDistance(link, rayCast(Float4(0.6f, 3.0f, 0.1f, 1.0f), -OneY<Float4>())), L"through it",
          LINE_INFO()
      );
      Assert::AreEqual(
          1.5f, nearestDistance(link, rayCast(Float4(-0.75f, 0.0f, 0.0f, 1.0f), OneX<Float4>())), 1e-5f,
          L"along it, from end to end", LINE_INFO()
      );
    }

    TEST_METHOD(aRayInsideAStraightPartLeavesThroughTheEnd) {
      const Link link(0.5f, 0.125f);
      // out of the torus around x = 0.5, through its outer circle of radius 0.5 at z = 0.375
      const auto inside = culledRayCast(Float4(0.0f, 0.0f, 0.375f, 1.0f), OneX<Float4>(), 1);
      Assert::AreEqual(0.5f + std::sqrt(0.25f - 0.140625f), nearestDistance(link, inside), 1e-5f, L"exit", LINE_INFO());
    }

    TEST_METHOD(aRayFromTheTubeMeetsItsOtherSide) {
      const Link link(0.5f, 0.125f);
      const auto inner = Float4(0.2f, 0.0f, -0.25f, 1.0f);
      Assert::AreEqual(
          0.5f, nearestDistance(link, rayCastFrom(link, inner, OneZ<Float4>())), 1e-5f, L"across the hole", LINE_INFO()
      );
      Assert::AreEqual(
          0.25f, nearestDistance(link, rayCastFrom(link, inner, -OneZ<Float4>())), 1e-5f, L"through the tube",
          LINE_INFO()
      );
    }

    TEST_METHOD(aHalfWidthOf1IsATorus) {
      Assert::AreEqual(
          2.0f, nearestDistance(Link(1.0f, 0.25f), rayCast(Float4(0.0f, 0.0f, 3.0f, 1.0f), -OneZ<Float4>())), 1e-5f,
          L"where the halves meet", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float2 shapes[] = {
          Float2(0.5f, 0.15f), Float2(0.3f, 0.05f), Float2(1.0f, 0.25f), Float2(0.9f, 0.4f), Float2(0.5f, 0.02f)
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
      const Link link(0.5f, 0.125f);
      const auto uAt = [&](const Float4 &origin, const Float4 &direction) {
        FacetIntersection hit{};
        link.findNearestIntersection(rayCast(origin, direction), nullptr, hit);
        return x(hit.texCoords);
      };
      // all the way: two half circles of radius 0.375 and two straight parts of length 1
      const auto whole = 0.75f * Pi<Float>() + 2.0f;
      Assert::AreEqual(0.5f, uAt(Float4(0.0f, 0.0f, -3.0f, 1.0f), OneZ<Float4>()), 1e-5f, L"at -z", LINE_INFO());
      Assert::AreEqual(
          0.5f + 0.25f / whole, uAt(Float4(0.25f, 0.0f, -3.0f, 1.0f), OneZ<Float4>()), 1e-5f, L"on towards +x",
          LINE_INFO()
      );
      Assert::AreEqual(0.75f, uAt(Float4(3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>()), 1e-5f, L"at +x", LINE_INFO());
      Assert::AreEqual(
          1.0f - 0.25f / whole, uAt(Float4(0.25f, 0.0f, 3.0f, 1.0f), -OneZ<Float4>()), 1e-5f, L"at +z, before the seam",
          LINE_INFO()
      );
      Assert::AreEqual(
          0.25f / whole, uAt(Float4(-0.25f, 0.0f, 3.0f, 1.0f), -OneZ<Float4>()), 1e-5f, L"at +z, after the seam",
          LINE_INFO()
      );
    }
  };
}
