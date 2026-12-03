#include "raytracing_tests.h"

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
      auto origin = Float4(3.0f, across, across, 1.0f);
      auto cast = rayCast(origin, -OneX<Float4>());
      for (const auto place : places) {
        Assert::AreEqual(place, x(origin) - nearestDistance(goursat, cast), 1e-5f, message, LINE_INFO());
        origin = Float4(place, across, across, 1.0f);
        cast = rayCastFrom(goursat, origin, -OneX<Float4>());
      }
      Assert::AreEqual(100.0f, nearestDistance(goursat, cast), message, LINE_INFO());
    }

  public:
    TEST_METHOD(touchesItsBoxWhateverItsHollowness) {
      for (const auto hollowness : {-1.0f, -0.3f, 0.0f, 0.3f, 0.45f, 0.9f}) {
        const Goursat goursat(hollowness);
        Assert::AreEqual(1.0f, max3(goursat.getBounding().maximum), L"the box", LINE_INFO());
        // farthest along an axis where the other coordinates' squares are the hollowness
        const auto across = std::sqrt(std::max(hollowness, 0.0f));
        Assert::AreEqual(
            2.0f, nearestDistance(goursat, rayCast(Float4(-3.0f, across, -across, 1.0f), OneX<Float4>())), 1e-5f,
            std::to_wstring(hollowness).c_str(), LINE_INFO()
        );
      }
    }

    TEST_METHOD(ofHollowness0ItIsTheQuarticSphere) {
      const Goursat goursat(0.0f);
      const QuarticSphere sphere;
      const auto direction = normalize3(Float4(-1.0f, -0.7f, 0.4f, 0.0f));
      for (const auto offset : {-0.5f, -0.3f, 0.0f, 0.2f, 0.6f}) {
        const auto origin = oneW(Float4(-4.0f) * direction + Float4(0.0f, offset, offset, 0.0f));
        FacetIntersection expected{};
        FacetIntersection actual{};
        const auto distance = sphere.findNearestIntersection(rayCast(origin, direction), nullptr, expected);
        Assert::IsTrue(distance < 100.0f, L"a hit", LINE_INFO());
        Assert::AreEqual(
            distance, goursat.findNearestIntersection(rayCast(origin, direction), nullptr, actual), 2e-6f, L"distance",
            LINE_INFO()
        );
        assertDirection(expected.surfaceNormal, actual.surfaceNormal, L"normal");
        Assert::AreEqual(x(expected.texCoords), x(actual.texCoords), 1e-5f, L"u", LINE_INFO());
        Assert::AreEqual(y(expected.texCoords), y(actual.texCoords), 1e-5f, L"v", LINE_INFO());
      }
    }

    // along the axis (x^2 - h)^2 + 2 h^2 = (1 - h)^2
    TEST_METHOD(itIsHollowBeforeItsFacesOpen) {
      const auto solid = std::sqrt(0.3f + std::sqrt(0.31f));
      assertCrossings(Goursat(0.3f), 0.0f, {solid, -solid}, L"solid");
      const auto root = std::sqrt(0.0679f);
      const auto outer = std::sqrt(0.39f + root);
      const auto inner = std::sqrt(0.39f - root);
      assertCrossings(Goursat(0.39f), 0.0f, {outer, inner, -inner, -outer}, L"a cavity");
      assertCrossings(Goursat(0.45f), 0.0f, {}, L"a hole in each face");
    }

    // (x^2 - h)^2 = (1 - h)^2 where y^2 = z^2 = h
    TEST_METHOD(itsEdgesPartWithTheHollowness) {
      assertCrossings(Goursat(0.45f), std::sqrt(0.45f), {1.0f, -1.0f}, L"along an edge of the frame");
      const auto inner = std::sqrt(0.4f);
      assertCrossings(Goursat(0.7f), std::sqrt(0.7f), {1.0f, inner, -inner, -1.0f}, L"through two parts");
    }

    TEST_METHOD(culledFacesAreSkipped) {
      const Goursat goursat(0.7f);
      const auto across = std::sqrt(0.7f);
      const auto outside = Float4(3.0f, across, across, 1.0f);
      Assert::AreEqual(
          3.0f - std::sqrt(0.4f), nearestDistance(goursat, culledRayCast(outside, -OneX<Float4>(), 1)), 1e-5f,
          L"out of the first part", LINE_INFO()
      );
      const auto between = Float4(0.0f, across, across, 1.0f);
      Assert::AreEqual(
          std::sqrt(0.4f), nearestDistance(goursat, culledRayCast(between, OneX<Float4>(), -1)), 1e-5f,
          L"into a part from between them", LINE_INFO()
      );
      Assert::AreEqual(
          1.0f, nearestDistance(goursat, culledRayCast(between, OneX<Float4>(), 1)), 1e-5f, L"and out of it",
          LINE_INFO()
      );
    }

    TEST_METHOD(normalsPointOutOfTheSolidAlsoInItsCavity) {
      const Goursat goursat(0.39f);
      FacetIntersection hit{};
      goursat.findNearestIntersection(rayCast(OneW<Float4>(), OneX<Float4>()), nullptr, hit);
      assertDirection(-OneX<Float4>(), hit.surfaceNormal, L"towards the center");
      goursat.findNearestIntersection(rayCast(Float4(3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>()), nullptr, hit);
      assertDirection(OneX<Float4>(), hit.surfaceNormal, L"outwards");
      Assert::IsTrue(hit.node == &goursat, L"node", LINE_INFO());
    }

    TEST_METHOD(missesBehindAndOutOfReach) {
      const Goursat goursat;
      const auto across = std::sqrt(0.45f);
      const auto origin = Float4(-3.0f, across, across, 1.0f);
      Assert::AreEqual(100.0f, nearestDistance(goursat, rayCast(origin, -OneX<Float4>())), L"behind", LINE_INFO());
      Assert::AreEqual(
          1.5f, nearestDistance(goursat, rayCast(origin, OneX<Float4>(), 1.5f)), L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      for (const auto hollowness : {-1.0f, -0.4f, 0.0f, 0.2f, 0.39f, 0.45f, 0.487f, 0.52f, 0.7f}) {
        const auto exact = static_cast<double>(hollowness);
        assertMatchesSignedDistance(Goursat(hollowness), [=](const double x, const double y, const double z) {
          return distanceFrom(exact, x, y, z);
        });
      }
    }
  };
}
