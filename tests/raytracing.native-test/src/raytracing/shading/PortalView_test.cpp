#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/BoxLightFaces.h>
#include <raytracing/shading/EnvironmentPortals.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/PortalView.h>

#include <cmath>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(PortalViewTest) {
    // A portal in a ceiling at the height 2, facing down: its middle at (centerX, 2, centerZ), its sizes along x and z
    static EnvironmentPortal ceilingPortal(
        const Float centerX, const Float centerZ, const Float halfWidth, const Float halfHeight
    ) {
      return EnvironmentPortal(
          Float4(centerX, Two<Float>(), centerZ, One<Float>()), OneX<Float4>(), OneZ<Float4>(), halfWidth, halfHeight
      );
    }

    // The same rectangle as a box light glowing down, for its form factor
    static LightInfo ceilingLight(const EnvironmentPortal &portal) {
      LightInfo light{};
      light.position = portal.center;
      light.halfExtents = Float4(portal.halfWidth, Zero<Float>(), portal.halfHeight, Zero<Float>());
      light.emittingFaces = LightInfo::faceBit(1, false);
      return light;
    }

    // A surface normal tilted from +y towards +x by the angle in degrees
    static Float4 tilted(const Float degrees) {
      const auto angle = degrees * Pi<Float>() / static_cast<Float>(180);
      return Float4(std::sin(angle), std::cos(angle), Zero<Float>(), Zero<Float>());
    }

    // The integral of the view's density over all directions: the sphere in cells of equal solid angles (by the
    // height and the angle around y), a direction in the middle of each
    static double integratedDensity(const PortalView &view) {
      constexpr auto Heights = 1024;
      constexpr auto Turns = 2048;
      auto sum = 0.0;
      for (auto row = 0; row < Heights; ++row) {
        const auto height = static_cast<Float>(-1.0 + 2.0 * (row + 0.5) / Heights);
        const auto radius = std::sqrt(One<Float>() - height * height);
        for (auto first = 0; first < Turns; first += 8) {
          alignas(YMM_ALIGNMENT) Float alongX[8];
          alignas(YMM_ALIGNMENT) Float alongZ[8];
          for (auto lane = 0; lane < 8; ++lane) {
            const auto angle = 2.0 * Pi<double>() * (first + lane + 0.5) / Turns;
            alongX[lane] = radius * static_cast<Float>(std::cos(angle));
            alongZ[lane] = radius * static_cast<Float>(std::sin(angle));
          }
          sum += static_cast<double>(
              horizontalSum(view.density(Float3x8(Float8(alongX), Float8(height), Float8(alongZ))))
          );
        }
      }
      return sum * 4.0 * Pi<double>() / (static_cast<double>(Heights) * Turns);
    }

    // The samples of the view, each max(N . L, 0) per its density, averaged: the projected solid angle of what the
    // point sees of the portals
    static Float sampledProjectedSolidAngle(const PortalView &view, const Float4 &normal, const ASizeT samples) {
      const auto offset = sequenceOffset2D(11u);
      auto sum = 0.0;
      for (auto first = Zero<ASizeT>(); first < samples; first += 8) {
        Float8 xiX, xiY, densities;
        sequencePoints2D(offset, first, xiX, xiY);
        const auto directions = view.sample(xiX, xiY, densities);
        const auto cosines = max(dot(directions, convert<Float3>(normal)), Zero<Float8>());
        sum += static_cast<double>(
            horizontalSum(select(densities > Zero<Float8>(), cosines / densities, Zero<Float8>()))
        );
      }
      return static_cast<Float>(sum / static_cast<double>(samples));
    }

  public:
    TEST_METHOD(theDensityOfAllDirectionsIsOne) {
      const auto whole = ceilingPortal(static_cast<Float>(0.3), static_cast<Float>(-0.2), One<Float>(), Half<Float>());
      const auto beside = ceilingPortal(static_cast<Float>(2.5), One<Float>(), Half<Float>(), One<Float>());
      const std::vector both{whole, beside};
      const auto one = EnvironmentPortals(std::span(&whole, 1));
      const auto two = EnvironmentPortals(std::span(both));
      // a portal above the point, one that the horizon of a tilted surface cuts, and two portals
      Assert::AreEqual(
          1.0, integratedDensity(PortalView(one, OneW<Float4>(), OneY<Float4>())), 0.01, L"above the point",
          LINE_INFO()
      );
      Assert::AreEqual(
          1.0, integratedDensity(PortalView(one, OneW<Float4>(), tilted(static_cast<Float>(-80)))), 0.01,
          L"cut by the horizon", LINE_INFO()
      );
      Assert::AreEqual(
          1.0, integratedDensity(PortalView(two, OneW<Float4>(), OneY<Float4>())), 0.01, L"two portals", LINE_INFO()
      );
    }

    // A point in the air sees all of the portal, below it too, and how much of all directions that is
    TEST_METHOD(aPointInTheAirHasNoHorizon) {
      const auto window = ceilingPortal(static_cast<Float>(0.3), static_cast<Float>(-0.2), One<Float>(), Half<Float>());
      const auto portals = EnvironmentPortals(std::span(&window, 1));
      for (const auto height : {0.0, 1.0, 1.5}) {
        const auto point = Float4(static_cast<Float>(0.2), static_cast<Float>(height), Zero<Float>(), One<Float>());
        const auto view = PortalView(portals, point);
        Assert::IsTrue(view.share() > Zero<Float>(), L"sees it", LINE_INFO());
        Assert::AreEqual(1.0, integratedDensity(view), 0.01, L"its density", LINE_INFO());
        // the solid angle: the samples' mean of 1 per density
        const auto offset = sequenceOffset2D(11u);
        auto solidAngle = 0.0;
        constexpr auto Samples = ASizeT{4096};
        for (auto first = Zero<ASizeT>(); first < Samples; first += 8) {
          Float8 xiX, xiY, densities;
          sequencePoints2D(offset, first, xiX, xiY);
          [[maybe_unused]] const auto directions = view.sample(xiX, xiY, densities);
          solidAngle += static_cast<double>(horizontalSum(One<Float8>() / densities)) / Samples;
        }
        const auto seen = static_cast<double>(portals.seenShares(Float3x8(convert<Float3>(point)))[0]);
        const auto expected = solidAngle / (4.0 * Pi<double>());
        Assert::AreEqual(expected, seen, 0.15 * expected, L"its share", LINE_INFO());
      }
      const auto outside = Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>());
      Assert::AreEqual(Zero<Float>(), PortalView(portals, outside).share(), L"behind it", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), portals.seenShares(Float3x8(convert<Float3>(outside)))[0], L"outside", LINE_INFO()
      );
    }

    TEST_METHOD(theSamplesPassThePortalWithTheirDensities) {
      const auto portal = ceilingPortal(static_cast<Float>(0.3), static_cast<Float>(-0.2), One<Float>(), Half<Float>());
      const auto portals = EnvironmentPortals(std::span(&portal, 1));
      const auto view = PortalView(portals, OneW<Float4>(), OneY<Float4>());
      Assert::AreEqual(EnvironmentPortals::sampleShare(), view.share(), L"the point sees it", LINE_INFO());
      const auto offset = sequenceOffset2D(5u);
      for (auto first = Zero<ASizeT>(); first < 256; first += 8) {
        Float8 xiX, xiY, densities;
        sequencePoints2D(offset, first, xiX, xiY);
        const auto directions = view.sample(xiX, xiY, densities);
        for (auto lane = Zero<ASizeT>(); lane < 8; ++lane) {
          const auto direction = convert<Float4>(aos(directions, lane));
          Assert::AreEqual(
              One<Float>(), length3(direction), static_cast<Float>(1e-5), L"a unit direction", LINE_INFO()
          );
          Assert::IsTrue(y(direction) > Zero<Float>(), L"towards the ceiling", LINE_INFO());
          // where it meets the portal's plane
          const auto reach = Two<Float>() / y(direction);
          const auto tolerance = static_cast<Float>(1e-4);
          Assert::IsTrue(
              std::abs(x(direction) * reach - static_cast<Float>(0.3)) <= One<Float>() + tolerance,
              L"within its width", LINE_INFO()
          );
          Assert::IsTrue(
              std::abs(z(direction) * reach + static_cast<Float>(0.2)) <= Half<Float>() + tolerance,
              L"within its height", LINE_INFO()
          );
          Assert::IsTrue(densities[lane] > Zero<Float>(), L"with a density", LINE_INFO());
          Assert::AreEqual(
              densities[lane], view.density(direction), static_cast<Float>(1e-4) * densities[lane],
              L"the density of one direction", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(theSamplesGiveThePortalsFormFactor) {
      // max(N . L, 0) per density averages to the projected solid angle of the rectangle, which Lambert's formula
      // gives exactly (BoxLightFaces): above the point, cut by the horizon of a tilted surface, and two portals
      const auto whole = ceilingPortal(static_cast<Float>(0.3), static_cast<Float>(-0.2), One<Float>(), Half<Float>());
      const auto beside = ceilingPortal(static_cast<Float>(2.5), One<Float>(), Half<Float>(), One<Float>());
      const std::vector both{whole, beside};
      const auto one = EnvironmentPortals(std::span(&whole, 1));
      const auto two = EnvironmentPortals(std::span(both));
      const auto exact = [](const EnvironmentPortal &portal, const Float4 &normal) {
        return BoxLightFaces(ceilingLight(portal), OneW<Float4>(), normal).projectedSolidAngle;
      };
      for (const auto degrees : floatArray({0.0, 40.0, -80.0})) {
        const auto normal = tilted(degrees);
        const auto expected = exact(whole, normal);
        Assert::IsTrue(expected > static_cast<Float>(0.01), L"the point sees the portal", LINE_INFO());
        Assert::AreEqual(
            expected, sampledProjectedSolidAngle(PortalView(one, OneW<Float4>(), normal), normal, 4096),
            static_cast<Float>(0.01) * expected, L"one portal", LINE_INFO()
        );
        const auto expectedBoth = expected + exact(beside, normal);
        Assert::AreEqual(
            expectedBoth, sampledProjectedSolidAngle(PortalView(two, OneW<Float4>(), normal), normal, 4096),
            static_cast<Float>(0.01) * expectedBoth, L"two portals", LINE_INFO()
        );
      }
    }

    TEST_METHOD(aPointBehindAPortalOrFacingAwaySeesNone) {
      const auto portal = ceilingPortal(Zero<Float>(), Zero<Float>(), One<Float>(), One<Float>());
      const auto portals = EnvironmentPortals(std::span(&portal, 1));
      const auto above = Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          Zero<Float>(), PortalView(portals, above, OneY<Float4>()).share(), L"behind it (it faces down)", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), PortalView(portals, above, -OneY<Float4>()).share(), L"behind it, facing it", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), PortalView(portals, OneW<Float4>(), -OneY<Float4>()).share(), L"below it, facing away",
          LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), PortalView().share(), L"without portals", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), PortalView(portals, above, OneY<Float4>()).density(OneY<Float4>()), L"no density", LINE_INFO()
      );
    }

    // A dim sky with a bright patch of 8 degrees around the direction up and a little along x: its brightness
    // towards 8 directions
    static Float8 patchySky(const Float3x8 &directions) {
      const auto towards = normalize3(Float4(static_cast<Float>(0.25), One<Float>(), Zero<Float>(), Zero<Float>()));
      const auto cosine = dot(directions, convert<Float3>(towards));
      return select(
          cosine > Float8(std::cos(static_cast<Float>(8) * Pi<Float>() / static_cast<Float>(180))),
          Float8(static_cast<Float>(20)), Float8(static_cast<Float>(0.05))
      );
    }

    // The samples of the view, each the sky's brightness times max(N . L, 0) per its density: their mean, the
    // irradiance through the portals, and the deviation of one sample
    static Float sampledIrradiance(
        const PortalView &view, const Float4 &normal, const ASizeT samples, Float &deviation
    ) {
      const auto offset = sequenceOffset2D(11u);
      auto sum = 0.0;
      auto squares = 0.0;
      for (auto first = Zero<ASizeT>(); first < samples; first += 8) {
        Float8 xiX, xiY, densities;
        sequencePoints2D(offset, first, xiX, xiY);
        const auto directions = view.sample(xiX, xiY, densities);
        const auto cosines = max(dot(directions, convert<Float3>(normal)), Zero<Float8>());
        const auto values =
            select(densities > Zero<Float8>(), patchySky(directions) * cosines / densities, Zero<Float8>());
        sum += static_cast<double>(horizontalSum(values));
        squares += static_cast<double>(horizontalSum(values * values));
      }
      const auto mean = sum / static_cast<double>(samples);
      deviation = static_cast<Float>(std::sqrt(std::max(squares / static_cast<double>(samples) - mean * mean, 0.0)));
      return static_cast<Float>(mean);
    }

    TEST_METHOD(withTablesTheDensityOfAllDirectionsIsOne) {
      const auto whole = ceilingPortal(static_cast<Float>(0.3), static_cast<Float>(-0.2), One<Float>(), Half<Float>());
      const auto beside = ceilingPortal(static_cast<Float>(2.5), One<Float>(), Half<Float>(), One<Float>());
      const std::vector both{whole, beside};
      const auto one = EnvironmentPortals(std::span(&whole, 1), patchySky);
      const auto two = EnvironmentPortals(std::span(both), patchySky);
      Assert::IsTrue(one.hasTables() && two.hasTables(), L"tables", LINE_INFO());
      Assert::AreEqual(
          two.tableStarts[0], two.tableStarts[1], L"portals of one frame share a table", LINE_INFO()
      );
      Assert::AreEqual(
          1.0, integratedDensity(PortalView(one, OneW<Float4>(), OneY<Float4>())), 0.01, L"above the point",
          LINE_INFO()
      );
      Assert::AreEqual(
          1.0, integratedDensity(PortalView(one, OneW<Float4>(), tilted(static_cast<Float>(-80)))), 0.01,
          L"cut by the horizon", LINE_INFO()
      );
      Assert::AreEqual(
          1.0, integratedDensity(PortalView(two, OneW<Float4>(), OneY<Float4>())), 0.01, L"two portals", LINE_INFO()
      );
    }

    TEST_METHOD(withTablesTheSamplesFollowTheBrightness) {
      // The irradiance of a sky with a bright patch through two portals: the same by directions even in the
      // rectified coordinates and by the tables, whose samples differ far less (each counts about the same: its
      // brightness per its density)
      const auto whole = ceilingPortal(static_cast<Float>(0.3), static_cast<Float>(-0.2), One<Float>(), Half<Float>());
      const auto beside = ceilingPortal(static_cast<Float>(2.5), One<Float>(), Half<Float>(), One<Float>());
      const std::vector both{whole, beside};
      const auto even = EnvironmentPortals(std::span(both));
      const auto tabled = EnvironmentPortals(std::span(both), patchySky);
      for (const auto degrees : floatArray({0.0, 40.0, -70.0})) {
        const auto normal = tilted(degrees);
        Float evenDeviation{};
        Float tabledDeviation{};
        const auto expected =
            sampledIrradiance(PortalView(even, OneW<Float4>(), normal), normal, 1 << 18, evenDeviation);
        const auto sampled =
            sampledIrradiance(PortalView(tabled, OneW<Float4>(), normal), normal, 1 << 14, tabledDeviation);
        Assert::IsTrue(expected > static_cast<Float>(0.05), L"light through the portals", LINE_INFO());
        Assert::AreEqual(expected, sampled, static_cast<Float>(0.02) * expected, L"the same light", LINE_INFO());
        Assert::IsTrue(
            tabledDeviation * static_cast<Float>(3) < evenDeviation, L"a third of the deviation at most", LINE_INFO()
        );
      }
      // the samples pass their portals with the densities of their directions
      const auto view = PortalView(tabled, OneW<Float4>(), OneY<Float4>());
      const auto offset = sequenceOffset2D(5u);
      for (auto first = Zero<ASizeT>(); first < 512; first += 8) {
        Float8 xiX, xiY, densities;
        sequencePoints2D(offset, first, xiX, xiY);
        const auto directions = view.sample(xiX, xiY, densities);
        for (auto lane = Zero<ASizeT>(); lane < 8; ++lane) {
          const auto direction = convert<Float4>(aos(directions, lane));
          Assert::IsTrue(y(direction) > Zero<Float>(), L"towards the ceiling", LINE_INFO());
          Assert::IsTrue(densities[lane] > Zero<Float>(), L"with a density", LINE_INFO());
          Assert::AreEqual(
              densities[lane], view.density(direction), static_cast<Float>(1e-3) * densities[lane],
              L"the density of one direction", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(portalsThatShowNoBrightnessCountNothing) {
      const auto portal = ceilingPortal(Zero<Float>(), Zero<Float>(), One<Float>(), One<Float>());
      // light from below alone: none through a portal in the ceiling
      const auto portals = EnvironmentPortals(std::span(&portal, 1), [](const Float3x8 &directions) {
        return select(dot(directions, convert<Float3>(OneY<Float4>())) < Zero<Float8>(), One<Float8>(), Zero<Float8>());
      });
      const auto view = PortalView(portals, OneW<Float4>(), OneY<Float4>());
      Assert::AreEqual(Zero<Float>(), view.share(), L"no share", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), view.density(OneY<Float4>()), L"no density", LINE_INFO());
    }

    TEST_METHOD(aPointBehindAnyPortalSeesNone) {
      // a window in the ceiling and one in the wall at x = -2, facing +x: the room is in front of both
      const auto ceiling = ceilingPortal(Zero<Float>(), Zero<Float>(), One<Float>(), One<Float>());
      const auto wall = EnvironmentPortal(
          Float4(-Two<Float>(), One<Float>(), Zero<Float>(), One<Float>()), OneY<Float4>(), OneZ<Float4>(),
          One<Float>(), One<Float>()
      );
      Assert::AreEqual(One<Float>(), x(wall.normal), static_cast<Float>(1e-6), L"facing +x", LINE_INFO());
      const std::vector both{ceiling, wall};
      const auto portals = EnvironmentPortals(std::span(both));
      const auto inside = OneW<Float4>() + OneY<Float4>();
      const auto outside = Float4(static_cast<Float>(-5), One<Float>(), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          EnvironmentPortals::sampleShare(), PortalView(portals, inside, OneY<Float4>()).share(), L"in the room",
          LINE_INFO()
      );
      // beyond the wall: below the ceiling's portal, in front of it, but outside the room
      Assert::AreEqual(
          Zero<Float>(), PortalView(portals, outside, OneY<Float4>()).share(), L"behind the wall's portal",
          LINE_INFO()
      );
      // in a portal's own plane (a wall flush with it), the other still counts
      const auto flush = Float4(-Two<Float>(), Half<Float>(), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          EnvironmentPortals::sampleShare(), PortalView(portals, flush, OneY<Float4>()).share(), L"in a portal's plane",
          LINE_INFO()
      );
    }

    TEST_METHOD(portalsBeyondTheFirstBlockCount) {
      // ten portals in a row: the last ones lie in the second block of lanes
      std::vector<EnvironmentPortal> row;
      auto expected = Zero<Float>();
      for (auto index = 0; index < 10; ++index) {
        row.push_back(ceilingPortal(
            static_cast<Float>(index) - static_cast<Float>(4.5), Zero<Float>(), static_cast<Float>(0.4),
            static_cast<Float>(0.4)
        ));
        expected += BoxLightFaces(ceilingLight(row.back()), OneW<Float4>(), OneY<Float4>()).projectedSolidAngle;
      }
      const auto portals = EnvironmentPortals(std::span(row));
      Assert::AreEqual(ASizeT{10}, portals.size(), L"all of them", LINE_INFO());
      const auto view = PortalView(portals, OneW<Float4>(), OneY<Float4>());
      Assert::AreEqual(
          expected, sampledProjectedSolidAngle(view, OneY<Float4>(), 4096), static_cast<Float>(0.01) * expected,
          L"their form factors", LINE_INFO()
      );
      // towards the last one's middle
      const auto towardsLast = normalize3(Float4(static_cast<Float>(4.5), Two<Float>(), Zero<Float>(), Zero<Float>()));
      Assert::IsTrue(view.density(towardsLast) > Zero<Float>(), L"the last one's directions", LINE_INFO());
      Assert::AreEqual(
          x1(view.density(Float3x8(convert<Float3>(towardsLast)))), view.density(towardsLast),
          static_cast<Float>(1e-5) * view.density(towardsLast), L"one direction as eight", LINE_INFO()
      );
    }
  };
}
