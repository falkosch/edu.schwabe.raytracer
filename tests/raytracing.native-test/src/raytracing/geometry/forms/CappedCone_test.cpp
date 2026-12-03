#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/CappedCone.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(CappedConeTest) {
    static void assertNormal(const Float4 &expected, const Float4 &actual, const wchar_t *message) {
      Assert::AreEqual(0.0f, length3(expected - actual), 1e-5f, message, LINE_INFO());
    }

  public:
    TEST_METHOD(boundsHoldTheLargerRadius) {
      const auto bounding = CappedCone(0.5f, 0.8f).getBounding();
      Assert::AreEqual(-0.8f, x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(-1.0f, y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(1.0f, y(bounding.maximum), L"max y", LINE_INFO());
      Assert::AreEqual(0.8f, z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(aCylinderIsHitOnItsSide) {
      const CappedCone cylinder(1.0f, 1.0f);
      FacetIntersection hit{};
      const auto distance =
          cylinder.findNearestIntersection(rayCast(Float4(-3.0f, 0.2f, 0.0f, 1.0f), OneX<Float4>()), nullptr, hit);
      Assert::AreEqual(2.0f, distance, 1e-5f, L"distance", LINE_INFO());
      assertNormal(-OneX<Float4>(), hit.surfaceNormal, L"outward");
      Assert::IsTrue(hit.node == &cylinder, L"node", LINE_INFO());
    }

    TEST_METHOD(theSidesNormalLeansWithItsSlope) {
      // radius 1 at the bottom, 0.5 at the top: at y = 0 the radius 0.75, the side leaning in by 0.25 per unit up
      FacetIntersection hit{};
      const auto distance =
          CappedCone(1.0f, 0.5f).findNearestIntersection(rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>()),
                                                         nullptr, hit);
      Assert::AreEqual(2.25f, distance, 1e-5f, L"distance", LINE_INFO());
      assertNormal(normalize3(Float4(-1.0f, 0.25f, 0.0f, 0.0f)), hit.surfaceNormal, L"leaning up");
    }

    TEST_METHOD(theCapsAreHitAlongTheAxis) {
      const CappedCone cone(1.0f, 0.5f);
      FacetIntersection top{};
      Assert::AreEqual(2.0f, cone.findNearestIntersection(rayCast(Float4(0.2f, 3.0f, 0.1f, 1.0f), -OneY<Float4>()),
                                                          nullptr, top),
                       1e-6f, L"the top", LINE_INFO());
      assertNormal(OneY<Float4>(), top.surfaceNormal, L"up");
      FacetIntersection bottom{};
      Assert::AreEqual(1.0f, cone.findNearestIntersection(rayCast(Float4(0.8f, -2.0f, 0.0f, 1.0f), OneY<Float4>()),
                                                          nullptr, bottom),
                       1e-6f, L"the bottom, wider", LINE_INFO());
      assertNormal(-OneY<Float4>(), bottom.surfaceNormal, L"down");
      FacetIntersection side{};
      // at x = 0.8 the top cap (radius 0.5) is missed: the side, of the radius 0.75 - 0.25 y = 0.8 at y = -0.2
      const auto distance =
          cone.findNearestIntersection(rayCast(Float4(0.8f, 3.0f, 0.0f, 1.0f), -OneY<Float4>()), nullptr, side);
      Assert::AreEqual(3.2f, distance, 1e-5f, L"the side below the top", LINE_INFO());
    }

    TEST_METHOD(aConeEndsInItsApex) {
      FacetIntersection hit{};
      // radius 1 at the bottom, 0 at the top: at y = 0.5 the radius 0.25
      const auto distance = CappedCone(1.0f, 0.0f).findNearestIntersection(
          rayCast(Float4(-2.0f, 0.5f, 0.0f, 1.0f), OneX<Float4>()), nullptr, hit
      );
      Assert::AreEqual(1.75f, distance, 1e-5f, L"distance", LINE_INFO());
      FacetIntersection above{};
      Assert::AreEqual(100.0f, CappedCone(1.0f, 0.0f).findNearestIntersection(
                                   rayCast(Float4(-2.0f, 1.2f, 0.0f, 1.0f), OneX<Float4>()), nullptr, above),
                       L"no other nappe beyond the apex", LINE_INFO());
    }

    TEST_METHOD(aRayAlongAGeneratorLineMeetsTheSideOnce) {
      // radius 1 below, 0 above: the side's slope (-1, 2) in x, y; the ray 0.25 inside it, from y = -2: through the
      // bottom cap at y = -1 (x = 0.75), out through the far side at y = 0.75 (x = -0.125, the radius 0.125)
      const CappedCone cone(1.0f, 0.0f);
      const auto origin = Float4(1.25f, -2.0f, 0.0f, 1.0f);
      const auto direction = normalize3(Float4(-1.0f, 2.0f, 0.0f, 0.0f));
      FacetIntersection hit{};
      Assert::AreEqual(std::sqrt(5.0f) / 2.0f, cone.findNearestIntersection(rayCast(origin, direction), nullptr, hit),
                       1e-5f, L"the bottom cap", LINE_INFO());
      Assert::AreEqual(2.75f * std::sqrt(5.0f) / 2.0f,
                       cone.findNearestIntersection(culledRayCast(origin, direction, 1), nullptr, hit), 1e-4f,
                       L"the side, once", LINE_INFO());
      assertNormal(normalize3(Float4(-2.0f, 1.0f, 0.0f, 0.0f)), hit.surfaceNormal, L"the far side: (x, -k w, z)");
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const CappedCone cone(1.0f, 0.5f);
      FacetIntersection hit{};
      const auto distance = cone.findNearestIntersection(
          culledRayCast(Float4(0.0f, 0.0f, 0.0f, 1.0f), OneY<Float4>(), 1), nullptr, hit
      );
      Assert::AreEqual(1.0f, distance, 1e-6f, L"the top from inside", LINE_INFO());
      Assert::AreEqual(100.0f, cone.findNearestIntersection(
                                   culledRayCast(Float4(0.0f, 0.0f, 0.0f, 1.0f), OneY<Float4>(), -1), nullptr, hit),
                       L"back faces culled", LINE_INFO());
      Assert::AreEqual(1.0f, cone.findNearestIntersection(
                                 culledRayCast(Float4(0.0f, -2.0f, 0.0f, 1.0f), OneY<Float4>(), -1), nullptr, hit),
                       1e-6f, L"the entry stays", LINE_INFO());
    }

    TEST_METHOD(missesBesideAndBehind) {
      const CappedCone cone(1.0f, 0.5f);
      FacetIntersection hit{};
      Assert::AreEqual(100.0f, cone.findNearestIntersection(
                                   rayCast(Float4(-3.0f, 0.0f, 1.2f, 1.0f), OneX<Float4>()), nullptr, hit),
                       L"beside", LINE_INFO());
      Assert::AreEqual(100.0f, cone.findNearestIntersection(
                                   rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>()), nullptr, hit),
                       L"behind", LINE_INFO());
      Assert::AreEqual(1.0f, cone.findNearestIntersection(
                                 rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>(), 1.0f), nullptr, hit),
                       L"out of reach", LINE_INFO());
    }

    TEST_METHOD(aLongerDirectionScalesTheDistance) {
      FacetIntersection hit{};
      const auto distance = CappedCone(1.0f, 1.0f).findNearestIntersection(
          rayCast(Float4(-3.0f, 0.2f, 0.0f, 1.0f), 4.0f * OneX<Float4>()), nullptr, hit
      );
      Assert::AreEqual(0.5f, distance, 1e-6f, L"t along the direction", LINE_INFO());
    }

    TEST_METHOD(aRayLeavingTheSurfaceDoesntMeetItThere) {
      const CappedCone cone(1.0f, 1.0f);
      FacetIntersection hit{};
      const auto fromSide = RayCast{
          Ray{Float4(-1.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>()}, Zero<Float4::VectorBoolType>(),
          Size2(0, reinterpret_cast<ASizeT>(&cone)), 100.0f
      };
      Assert::AreEqual(2.0f, cone.findNearestIntersection(fromSide, nullptr, hit), 1e-5f, L"the far side",
                       LINE_INFO());
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      // the exact signed distance: from the nearer cap or from the side's line in the meridian plane
      const auto distanceFrom =
          [](const double bottom, const double top, const double x, const double y, const double z) {
            const auto across = std::hypot(x, z);
            const auto beyondCap = std::max(across - (y < 0.0 ? bottom : top), 0.0);
            const auto above = std::abs(y) - 1.0;
            const auto slope = top - bottom;
            const auto along = std::clamp(((top - across) * slope + (1.0 - y) * 2.0) / (slope * slope + 4.0), 0.0, 1.0);
            const auto beyondSide = across - top + slope * along;
            const auto fromSide = std::hypot(beyondSide, y - 1.0 + 2.0 * along);
            const auto distance = std::min(std::hypot(beyondCap, above), fromSide);
            return beyondSide < 0.0 && above < 0.0 ? -distance : distance;
          };
      const Float2 shapes[] = {Float2(1.0f, 1.0f), Float2(1.0f, 0.5f), Float2(1.0f, 0.0f), Float2(0.2f, 0.9f)};
      for (const auto &radii : shapes) {
        const auto bottom = static_cast<double>(x(radii));
        const auto top = static_cast<double>(y(radii));
        assertMatchesSignedDistance(
            CappedCone(x(radii), y(radii)),
            [=](const double x, const double y, const double z) { return distanceFrom(bottom, top, x, y, z); }
        );
      }
    }

    TEST_METHOD(textureCoordinatesWrapTheSideAndMapTheCaps) {
      const CappedCone cone(1.0f, 1.0f);
      FacetIntersection side{};
      // the side at +x: a quarter turn from -z towards +x, halfway up
      cone.findNearestIntersection(rayCast(Float4(3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>()), nullptr, side);
      Assert::AreEqual(0.75f, x(side.texCoords), 1e-5f, L"u", LINE_INFO());
      Assert::AreEqual(0.5f, y(side.texCoords), 1e-6f, L"v", LINE_INFO());
      FacetIntersection top{};
      cone.findNearestIntersection(rayCast(Float4(0.5f, 3.0f, -0.5f, 1.0f), -OneY<Float4>()), nullptr, top);
      Assert::AreEqual(0.75f, x(top.texCoords), 1e-6f, L"cap u", LINE_INFO());
      Assert::AreEqual(0.75f, y(top.texCoords), 1e-6f, L"cap v", LINE_INFO());
    }
  };
}
