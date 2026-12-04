#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/CappedCone.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(CappedConeTest) {
    static void assertNormal(const Float4 &expected, const Float4 &actual, const wchar_t *message) {
      Assert::AreEqual(Zero<Float>(), length3(expected - actual), static_cast<Float>(1e-5), message, LINE_INFO());
    }

  public:
    TEST_METHOD(boundsHoldTheLargerRadius) {
      const auto bounding = CappedCone(Half<Float>(), static_cast<Float>(0.8)).getBounding();
      Assert::AreEqual(static_cast<Float>(-0.8), x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(bounding.maximum), L"max y", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.8), z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(aCylinderIsHitOnItsSide) {
      const CappedCone cylinder(One<Float>(), One<Float>());
      FacetIntersection hit{};
      const auto distance = cylinder.findNearestIntersection(
          rayCast(Float4(static_cast<Float>(-3), static_cast<Float>(0.2), Zero<Float>(), One<Float>()), OneX<Float4>()),
          nullptr, hit
      );
      Assert::AreEqual(Two<Float>(), distance, static_cast<Float>(1e-5), L"distance", LINE_INFO());
      assertNormal(-OneX<Float4>(), hit.surfaceNormal, L"outward");
      Assert::IsTrue(hit.node == &cylinder, L"node", LINE_INFO());
    }

    TEST_METHOD(theSidesNormalLeansWithItsSlope) {
      // radius 1 at the bottom, 0.5 at the top: at y = 0 the radius 0.75, the side leaning in by 0.25 per unit up
      FacetIntersection hit{};
      const auto distance =
          CappedCone(One<Float>(), Half<Float>())
              .findNearestIntersection(
                  rayCast(Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>()),
                  nullptr, hit
              );
      Assert::AreEqual(static_cast<Float>(2.25), distance, static_cast<Float>(1e-5), L"distance", LINE_INFO());
      assertNormal(
          normalize3(Float4(NegativeOne<Float>(), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>())),
          hit.surfaceNormal, L"leaning up"
      );
    }

    TEST_METHOD(theCapsAreHitAlongTheAxis) {
      const CappedCone cone(One<Float>(), Half<Float>());
      FacetIntersection top{};
      Assert::AreEqual(
          Two<Float>(),
          cone.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(0.2), static_cast<Float>(3), static_cast<Float>(0.1), One<Float>()),
                  -OneY<Float4>()
              ),
              nullptr, top
          ),
          static_cast<Float>(1e-6), L"the top", LINE_INFO()
      );
      assertNormal(OneY<Float4>(), top.surfaceNormal, L"up");
      FacetIntersection bottom{};
      Assert::AreEqual(
          One<Float>(),
          cone.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(0.8), NegativeTwo<Float>(), Zero<Float>(), One<Float>()), OneY<Float4>()
              ),
              nullptr, bottom
          ),
          static_cast<Float>(1e-6), L"the bottom, wider", LINE_INFO()
      );
      assertNormal(-OneY<Float4>(), bottom.surfaceNormal, L"down");
      FacetIntersection side{};
      // at x = 0.8 the top cap (radius 0.5) is missed: the side, of the radius 0.75 - 0.25 y = 0.8 at y = -0.2
      const auto distance = cone.findNearestIntersection(
          rayCast(Float4(static_cast<Float>(0.8), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>()),
          nullptr, side
      );
      Assert::AreEqual(
          static_cast<Float>(3.2), distance, static_cast<Float>(1e-5), L"the side below the top", LINE_INFO()
      );
    }

    TEST_METHOD(aConeEndsInItsApex) {
      FacetIntersection hit{};
      // radius 1 at the bottom, 0 at the top: at y = 0.5 the radius 0.25
      const auto distance =
          CappedCone(One<Float>(), Zero<Float>())
              .findNearestIntersection(
                  rayCast(Float4(NegativeTwo<Float>(), Half<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>()),
                  nullptr, hit
              );
      Assert::AreEqual(static_cast<Float>(1.75), distance, static_cast<Float>(1e-5), L"distance", LINE_INFO());
      FacetIntersection above{};
      Assert::AreEqual(
          static_cast<Float>(100),
          CappedCone(One<Float>(), Zero<Float>())
              .findNearestIntersection(
                  rayCast(
                      Float4(NegativeTwo<Float>(), static_cast<Float>(1.2), Zero<Float>(), One<Float>()), OneX<Float4>()
                  ),
                  nullptr, above
              ),
          L"no other nappe beyond the apex", LINE_INFO()
      );
    }

    TEST_METHOD(aRayAlongAGeneratorLineMeetsTheSideOnce) {
      // radius 1 below, 0 above: the side's slope (-1, 2) in x, y; the ray 0.25 inside it, from y = -2: through the
      // bottom cap at y = -1 (x = 0.75), out through the far side at y = 0.75 (x = -0.125, the radius 0.125)
      const CappedCone cone(One<Float>(), Zero<Float>());
      const auto origin = Float4(static_cast<Float>(1.25), NegativeTwo<Float>(), Zero<Float>(), One<Float>());
      const auto direction = normalize3(Float4(NegativeOne<Float>(), Two<Float>(), Zero<Float>(), Zero<Float>()));
      FacetIntersection hit{};
      Assert::AreEqual(
          std::sqrt(static_cast<Float>(5)) / Two<Float>(),
          cone.findNearestIntersection(rayCast(origin, direction), nullptr, hit), static_cast<Float>(1e-5),
          L"the bottom cap", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(2.75) * std::sqrt(static_cast<Float>(5)) / Two<Float>(),
          cone.findNearestIntersection(culledRayCast(origin, direction, 1), nullptr, hit), static_cast<Float>(1e-4),
          L"the side, once", LINE_INFO()
      );
      assertNormal(
          normalize3(Float4(NegativeTwo<Float>(), One<Float>(), Zero<Float>(), Zero<Float>())), hit.surfaceNormal,
          L"the far side: (x, -k w, z)"
      );
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const CappedCone cone(One<Float>(), Half<Float>());
      FacetIntersection hit{};
      const auto distance = cone.findNearestIntersection(
          culledRayCast(OneW<Float4>(), OneY<Float4>(), 1), nullptr, hit
      );
      Assert::AreEqual(One<Float>(), distance, static_cast<Float>(1e-6), L"the top from inside", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(100), cone.findNearestIntersection(
                                   culledRayCast(OneW<Float4>(), OneY<Float4>(), -1), nullptr, hit),
                       L"back faces culled", LINE_INFO());
      Assert::AreEqual(
          One<Float>(),
          cone.findNearestIntersection(
              culledRayCast(
                  Float4(Zero<Float>(), NegativeTwo<Float>(), Zero<Float>(), One<Float>()), OneY<Float4>(), -1
              ),
              nullptr, hit
          ),
          static_cast<Float>(1e-6), L"the entry stays", LINE_INFO()
      );
    }

    TEST_METHOD(missesBesideAndBehind) {
      const CappedCone cone(One<Float>(), Half<Float>());
      FacetIntersection hit{};
      Assert::AreEqual(
          static_cast<Float>(100),
          cone.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(-3), Zero<Float>(), static_cast<Float>(1.2), One<Float>()), OneX<Float4>()
              ),
              nullptr, hit
          ),
          L"beside", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          cone.findNearestIntersection(
              rayCast(Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()),
              nullptr, hit
          ),
          L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(),
          cone.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>(),
                  One<Float>()
              ),
              nullptr, hit
          ),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(aLongerDirectionScalesTheDistance) {
      FacetIntersection hit{};
      const auto distance =
          CappedCone(One<Float>(), One<Float>())
              .findNearestIntersection(
                  rayCast(
                      Float4(static_cast<Float>(-3), static_cast<Float>(0.2), Zero<Float>(), One<Float>()),
                      static_cast<Float>(4) * OneX<Float4>()
                  ),
                  nullptr, hit
              );
      Assert::AreEqual(Half<Float>(), distance, static_cast<Float>(1e-6), L"t along the direction", LINE_INFO());
    }

    TEST_METHOD(aRayLeavingTheSurfaceDoesntMeetItThere) {
      const CappedCone cone(One<Float>(), One<Float>());
      FacetIntersection hit{};
      const auto fromSide = RayCast{
          Ray{Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>()},
          Zero<Float4::VectorBoolType>(), Size2(0, reinterpret_cast<ASizeT>(&cone)), static_cast<Float>(100)
      };
      Assert::AreEqual(
          Two<Float>(), cone.findNearestIntersection(fromSide, nullptr, hit), static_cast<Float>(1e-5), L"the far side",
          LINE_INFO()
      );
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
      const Float2 shapes[] = {
          One<Float2>(), Float2(One<Float>(), Half<Float>()), OneX<Float2>(),
          Float2(static_cast<Float>(0.2), static_cast<Float>(0.9))
      };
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
      const CappedCone cone(One<Float>(), One<Float>());
      FacetIntersection side{};
      // the side at +x: a quarter turn from -z towards +x, halfway up
      cone.findNearestIntersection(
          rayCast(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()), nullptr,
          side
      );
      Assert::AreEqual(static_cast<Float>(0.75), x(side.texCoords), static_cast<Float>(1e-5), L"u", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(side.texCoords), static_cast<Float>(1e-6), L"v", LINE_INFO());
      FacetIntersection top{};
      cone.findNearestIntersection(
          rayCast(Float4(Half<Float>(), static_cast<Float>(3), -Half<Float>(), One<Float>()), -OneY<Float4>()), nullptr,
          top
      );
      Assert::AreEqual(static_cast<Float>(0.75), x(top.texCoords), static_cast<Float>(1e-6), L"cap u", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.75), y(top.texCoords), static_cast<Float>(1e-6), L"cap v", LINE_INFO());
    }
  };
}
