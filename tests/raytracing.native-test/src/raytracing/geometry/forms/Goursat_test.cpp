#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/QuarticSphere.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>

namespace raytracer::test {
  TEST_CLASS(GoursatTest) {
    // Outside its box the distance from that, else a lower bound by the function's greatest slope in there; next to the
    // surface per the slope there
    static double distanceFrom(const double hollowness, const double x, const double y, const double z) {
      const auto beyondBox = std::max({std::abs(x), std::abs(y), std::abs(z)}) - 1.0;
      if (beyondBox > 0.02) {
        return beyondBox;
      }
      const auto beyondX = x * x - hollowness;
      const auto beyondY = y * y - hollowness;
      const auto beyondZ = z * z - hollowness;
      const auto squaredRadius =
          (1.0 - hollowness) * (1.0 - hollowness) + 2.0 * std::pow(std::min(hollowness, 0.0), 2.0);
      const auto value = beyondX * beyondX + beyondY * beyondY + beyondZ * beyondZ - squaredRadius;
      const auto nextToIt = value / std::max(4.0 * std::hypot(x * beyondX, y * beyondY, z * beyondZ), 1e-9);
      return std::abs(nextToIt) < 1e-3 ? nextToIt : value / (7.1 * (1.05 + std::abs(hollowness)));
    }

    // Where a ray from x = 3 along -x crosses the surface, one after the other, each from the one before
    static void assertCrossings(
        const Goursat &goursat, const Float across, const std::initializer_list<Float> places, const wchar_t *message
    ) {
      auto origin = Float4(static_cast<Float>(3), across, across, One<Float>());
      auto cast = rayCast(origin, -OneX<Float4>());
      for (const auto place : places) {
        Assert::AreEqual(
            place, x(origin) - nearestDistance(goursat, cast), static_cast<Float>(1e-5), message, LINE_INFO()
        );
        origin = Float4(place, across, across, One<Float>());
        cast = rayCastFrom(goursat, origin, -OneX<Float4>());
      }
      Assert::AreEqual(static_cast<Float>(100), nearestDistance(goursat, cast), message, LINE_INFO());
    }

  public:
    TEST_METHOD(touchesItsBoxWhateverItsHollowness) {
      for (const auto hollowness : floatArray({-1.0, -0.3, 0.0, 0.3, 0.45, 0.9})) {
        const Goursat goursat(hollowness);
        Assert::AreEqual(One<Float>(), max3(goursat.getBounding().maximum), L"the box", LINE_INFO());
        // farthest along an axis where the other coordinates' squares are the hollowness
        const auto across = std::sqrt(std::max(hollowness, Zero<Float>()));
        Assert::AreEqual(
            Two<Float>(),
            nearestDistance(
                goursat, rayCast(Float4(static_cast<Float>(-3), across, -across, One<Float>()), OneX<Float4>())
            ),
            static_cast<Float>(1e-5), std::to_wstring(hollowness).c_str(), LINE_INFO()
        );
      }
    }

    TEST_METHOD(ofHollowness0ItIsTheQuarticSphere) {
      const Goursat goursat(Zero<Float>());
      const QuarticSphere sphere;
      const auto direction =
          normalize3(Float4(NegativeOne<Float>(), static_cast<Float>(-0.7), static_cast<Float>(0.4), Zero<Float>()));
      for (const auto offset : floatArray({-0.5, -0.3, 0.0, 0.2, 0.6})) {
        const auto origin =
            oneW(Float4(static_cast<Float>(-4)) * direction + Float4(Zero<Float>(), offset, offset, Zero<Float>()));
        FacetIntersection expected{};
        FacetIntersection actual{};
        const auto distance = sphere.findNearestIntersection(rayCast(origin, direction), nullptr, expected);
        Assert::IsTrue(distance < static_cast<Float>(100), L"a hit", LINE_INFO());
        Assert::AreEqual(
            distance, goursat.findNearestIntersection(rayCast(origin, direction), nullptr, actual),
            static_cast<Float>(2e-6), L"distance", LINE_INFO()
        );
        assertDirection(expected.surfaceNormal, actual.surfaceNormal, L"normal");
        Assert::AreEqual(x(expected.texCoords), x(actual.texCoords), static_cast<Float>(1e-5), L"u", LINE_INFO());
        Assert::AreEqual(y(expected.texCoords), y(actual.texCoords), static_cast<Float>(1e-5), L"v", LINE_INFO());
      }
    }

    // along the axis (x^2 - h)^2 + 2 h^2 = (1 - h)^2
    TEST_METHOD(itIsHollowBeforeItsFacesOpen) {
      const auto solid = std::sqrt(static_cast<Float>(0.3) + std::sqrt(static_cast<Float>(0.31)));
      assertCrossings(Goursat(static_cast<Float>(0.3)), Zero<Float>(), {solid, -solid}, L"solid");
      const auto root = std::sqrt(static_cast<Float>(0.0679));
      const auto outer = std::sqrt(static_cast<Float>(0.39) + root);
      const auto inner = std::sqrt(static_cast<Float>(0.39) - root);
      assertCrossings(Goursat(static_cast<Float>(0.39)), Zero<Float>(), {outer, inner, -inner, -outer}, L"a cavity");
      assertCrossings(Goursat(static_cast<Float>(0.45)), Zero<Float>(), {}, L"a hole in each face");
    }

    // (x^2 - h)^2 = (1 - h)^2 where y^2 = z^2 = h
    TEST_METHOD(itsEdgesPartWithTheHollowness) {
      assertCrossings(
          Goursat(static_cast<Float>(0.45)), std::sqrt(static_cast<Float>(0.45)), {One<Float>(), NegativeOne<Float>()},
          L"along an edge of the frame"
      );
      const auto inner = std::sqrt(static_cast<Float>(0.4));
      assertCrossings(
          Goursat(static_cast<Float>(0.7)), std::sqrt(static_cast<Float>(0.7)),
          {One<Float>(), inner, -inner, NegativeOne<Float>()}, L"through two parts"
      );
    }

    TEST_METHOD(culledFacesAreSkipped) {
      const Goursat goursat(static_cast<Float>(0.7));
      const auto across = std::sqrt(static_cast<Float>(0.7));
      const auto outside = Float4(static_cast<Float>(3), across, across, One<Float>());
      Assert::AreEqual(
          static_cast<Float>(3) - std::sqrt(static_cast<Float>(0.4)),
          nearestDistance(goursat, culledRayCast(outside, -OneX<Float4>(), 1)), static_cast<Float>(1e-5),
          L"out of the first part", LINE_INFO()
      );
      const auto between = Float4(Zero<Float>(), across, across, One<Float>());
      Assert::AreEqual(
          std::sqrt(static_cast<Float>(0.4)), nearestDistance(goursat, culledRayCast(between, OneX<Float4>(), -1)),
          static_cast<Float>(1e-5), L"into a part from between them", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), nearestDistance(goursat, culledRayCast(between, OneX<Float4>(), 1)), static_cast<Float>(1e-5),
          L"and out of it", LINE_INFO()
      );
    }

    TEST_METHOD(normalsPointOutOfTheSolidAlsoInItsCavity) {
      const Goursat goursat(static_cast<Float>(0.39));
      FacetIntersection hit{};
      goursat.findNearestIntersection(rayCast(OneW<Float4>(), OneX<Float4>()), nullptr, hit);
      assertDirection(-OneX<Float4>(), hit.surfaceNormal, L"towards the center");
      goursat.findNearestIntersection(
          rayCast(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()), nullptr,
          hit
      );
      assertDirection(OneX<Float4>(), hit.surfaceNormal, L"outwards");
      Assert::IsTrue(hit.node == &goursat, L"node", LINE_INFO());
    }

    TEST_METHOD(missesBehindAndOutOfReach) {
      const Goursat goursat;
      const auto across = std::sqrt(static_cast<Float>(0.45));
      const auto origin = Float4(static_cast<Float>(-3), across, across, One<Float>());
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(goursat, rayCast(origin, -OneX<Float4>())), L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          OneHalf<Float>(), nearestDistance(goursat, rayCast(origin, OneX<Float4>(), OneHalf<Float>())),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      for (const auto hollowness : floatArray({-1.0, -0.4, 0.0, 0.2, 0.39, 0.45, 0.487, 0.52, 0.7})) {
        const auto exact = static_cast<double>(hollowness);
        assertMatchesSignedDistance(Goursat(hollowness), [=](const double x, const double y, const double z) {
          return distanceFrom(exact, x, y, z);
        });
      }
    }
  };
}
