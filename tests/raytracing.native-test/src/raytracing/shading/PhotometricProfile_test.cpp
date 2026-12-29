#include "raytracing_tests.h"

#include <raytracing/shading/PhotometricLightGeometry.h>
#include <raytracing/shading/PhotometricProfile.h>

#include <cmath>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>

namespace raytracer::test {
  TEST_CLASS(PhotometricProfileTest) {
    // A profile of type C: vertical angles 0, 45, 90, horizontal 0 and 90 (both vertical planes symmetric): 100, 50,
    // 0 in C = 0, 100, 100, 0 in C = 90 (the nadir alike in every plane); the multiplier 2 cancels
    static constexpr auto Quadrant = "IESNA:LM-63-2002\r\n[TEST] quadrant\r\nTILT=NONE\r\n"
                                     "1 1000 2 3 2 1 2 0 0 0\r\n1 1 100\r\n0 45 90\r\n0 90\r\n100 50 0\r\n100 100 0\r\n";

    // The intensity in the direction at gamma from the nadir and C around it, in degrees
    static Float at(const PhotometricProfile &profile, const Float gamma, const Float c) {
      const auto g = gamma * std::numbers::pi_v<Float> / static_cast<Float>(180);
      const auto h = c * std::numbers::pi_v<Float> / static_cast<Float>(180);
      alignas(YMM_ALIGNMENT) Float lanes[Float8::SIZE];
      store(profile.intensities(Float8(std::cos(g)), Float8(std::sin(g) * std::cos(h)), Float8(std::sin(g) * std::sin(h))),
            lanes);
      return lanes[0];
    }

    // The luminous opening of a file with the version line (none for LM-63-1986) and the units type, width, length and
    // height
    static PhotometricOpening openingOf(const std::string &version, const std::string &dimensions) {
      const auto text = version + "[TEST] opening\r\nTILT=NONE\r\n1 1000 1 3 1 1 " + dimensions
                        + "\r\n1 1 100\r\n0 45 90\r\n0\r\n10 5 0\r\n";
      const auto profile = PhotometricProfile::parse(text);
      Assert::IsTrue(profile.has_value(), L"reads", LINE_INFO());
      return profile->opening();
    }

    static void assertOpening(
        const PhotometricOpening &opening, const PhotometricOutline outline, const Float length, const Float width,
        const Float height, const wchar_t *const message
    ) {
      constexpr auto Tolerance = static_cast<Float>(1e-6);
      Assert::IsTrue(outline == opening.outline, message, LINE_INFO());
      Assert::AreEqual(length, opening.length, Tolerance, message, LINE_INFO());
      Assert::AreEqual(width, opening.width, Tolerance, message, LINE_INFO());
      Assert::AreEqual(height, opening.height, Tolerance, message, LINE_INFO());
    }

  public:
    TEST_METHOD(theLuminousOpeningIsTheFilesInMetres) {
      // width 0.3 across the plane C = 0, length 0.6 along it; in feet (units type 1) times 0.3048
      static constexpr auto Since2002 = "IESNA:LM-63-2002\r\n";
      assertOpening(
          openingOf(Since2002, "2 0.3 0.6 0"), PhotometricOutline::Rectangle, static_cast<Float>(0.6),
          static_cast<Float>(0.3), Zero<Float>(), L"a rectangle in metres"
      );
      assertOpening(
          openingOf(Since2002, "1 1 2 0.5"), PhotometricOutline::Rectangle, static_cast<Float>(0.6096),
          static_cast<Float>(0.3048), static_cast<Float>(0.1524), L"with luminous sides, in feet"
      );
      assertOpening(
          openingOf(Since2002, "2 0 0 0"), PhotometricOutline::None, Zero<Float>(), Zero<Float>(), Zero<Float>(),
          L"a point"
      );
      // the example of LM-63-2002's annex C writes a space into its version line
      assertOpening(
          openingOf("IESNA: LM-63-2002\r\n", "2 -0.1 1.2 -0.1"), PhotometricOutline::Rectangle,
          static_cast<Float>(1.2), static_cast<Float>(0.1), static_cast<Float>(0.1), L"the annex's version line"
      );
    }

    TEST_METHOD(openingsWithAHeightAreSolids) {
      static constexpr auto Since2002 = "IESNA:LM-63-2002\r\n";
      static constexpr auto Before = "IESNA:LM-63-1995\r\n";
      const auto solid = [](const char *const version, const char *const dimensions) {
        return openingOf(version, dimensions).solid;
      };
      Assert::IsTrue(solid(Since2002, "2 0.3 0.6 0") == PhotometricSolidKind::None, L"flat", LINE_INFO());
      Assert::IsTrue(solid(Since2002, "2 0.3 0.6 0.1") == PhotometricSolidKind::Box, L"luminous sides", LINE_INFO());
      Assert::IsTrue(solid(Since2002, "2 -0.3 -0.3 0.1") == PhotometricSolidKind::Cylinder, L"a standing cylinder",
                     LINE_INFO());
      Assert::IsTrue(solid(Since2002, "2 -0.3 -0.3 -0.3") == PhotometricSolidKind::Ellipsoid, L"a sphere",
                     LINE_INFO());
      Assert::IsTrue(solid(Since2002, "2 -0.1 1.2 -0.1") == PhotometricSolidKind::CylinderAlongLength,
                     L"lying along the length", LINE_INFO());
      Assert::IsTrue(solid(Since2002, "2 1.2 -0.1 -0.1") == PhotometricSolidKind::CylinderAlongWidth,
                     L"lying along the width", LINE_INFO());
      Assert::IsTrue(solid(Since2002, "2 0 0 0.2") == PhotometricSolidKind::None, L"nothing across the axis",
                     LINE_INFO());
      Assert::IsTrue(solid(Before, "2 -0.4 0 0.2") == PhotometricSolidKind::Cylinder, L"1995's cylinder", LINE_INFO());
      Assert::IsTrue(solid(Before, "2 -0.4 0 -0.4") == PhotometricSolidKind::Ellipsoid, L"1995's sphere",
                     LINE_INFO());
      Assert::IsTrue(solid(Before, "2 0 1.2 -0.1") == PhotometricSolidKind::CylinderAlongLength,
                     L"1995's cylinder along the length", LINE_INFO());
      Assert::IsTrue(solid(Before, "2 1.2 0 -0.1") == PhotometricSolidKind::CylinderAlongWidth,
                     L"1995's cylinder along the width", LINE_INFO());
    }

    TEST_METHOD(roundOpeningsSince2002HaveTwoNegativeExtents) {
      // LM-63-2002, table 1, by the outline across the axis; LM-63-2019 reads the same
      for (const auto *const version : {"IESNA:LM-63-2002\r\n", "IES:LM-63-2019\r\n"}) {
        const auto two = static_cast<Float>(0.2);
        const auto three = static_cast<Float>(0.3);
        const auto four = static_cast<Float>(0.4);
        const auto five = Half<Float>();
        assertOpening(openingOf(version, "2 -0.4 -0.4 0"), PhotometricOutline::Ellipse, four, four, Zero<Float>(),
                      L"circular");
        assertOpening(openingOf(version, "2 -0.3 -0.5 0"), PhotometricOutline::Ellipse, five, three, Zero<Float>(),
                      L"an ellipse");
        assertOpening(openingOf(version, "2 -0.4 -0.4 0.2"), PhotometricOutline::Ellipse, four, four, two,
                      L"a vertical cylinder");
        assertOpening(openingOf(version, "2 -0.4 -0.4 -0.4"), PhotometricOutline::Ellipse, four, four, four,
                      L"a sphere");
        assertOpening(openingOf(version, "2 -0.3 -0.5 -0.2"), PhotometricOutline::Ellipse, five, three, two,
                      L"a spheroid");
        assertOpening(openingOf(version, "2 -0.2 0.5 -0.2"), PhotometricOutline::Rectangle, five, two, two,
                      L"a lying cylinder along the photometric horizontal");
        assertOpening(openingOf(version, "2 0.5 -0.2 -0.2"), PhotometricOutline::Rectangle, two, five, two,
                      L"a lying cylinder across it");
        assertOpening(openingOf(version, "2 -0.4 0 -0.4"), PhotometricOutline::None, Zero<Float>(), Zero<Float>(),
                      four, L"a circle standing along the axis");
      }
    }

    TEST_METHOD(roundOpeningsBefore2002HaveOneNegativeExtent) {
      // LM-63-1995's forms (1991's and 1986's files, which have another version line or none, read the same): three
      // of them mean other shapes since 2002
      for (const auto *const version : {"IESNA:LM-63-1995\r\n", "IESNA91\r\n", ""}) {
        const auto one = static_cast<Float>(0.1);
        const auto two = static_cast<Float>(0.2);
        const auto three = static_cast<Float>(0.3);
        const auto four = static_cast<Float>(0.4);
        const auto five = Half<Float>();
        assertOpening(openingOf(version, "2 -0.4 0 0"), PhotometricOutline::Ellipse, four, four, Zero<Float>(),
                      L"circular");
        assertOpening(openingOf(version, "2 -0.4 0 0.2"), PhotometricOutline::Ellipse, four, four, two,
                      L"a vertical cylinder");
        assertOpening(openingOf(version, "2 -0.4 0 -0.4"), PhotometricOutline::Ellipse, four, four, four,
                      L"a sphere (since 2002 a standing circle)");
        assertOpening(openingOf(version, "2 0 0.5 -0.1"), PhotometricOutline::Rectangle, five, one, one,
                      L"a lying cylinder along the length");
        assertOpening(openingOf(version, "2 0.5 0 -0.1"), PhotometricOutline::Rectangle, one, five, one,
                      L"a lying cylinder along the width");
        assertOpening(openingOf(version, "2 -0.3 0.5 0"), PhotometricOutline::Ellipse, five, three, Zero<Float>(),
                      L"an ellipse along the length");
        assertOpening(openingOf(version, "2 0.3 -0.5 0"), PhotometricOutline::Ellipse, five, three, Zero<Float>(),
                      L"an ellipse along the width");
        assertOpening(openingOf(version, "2 -0.3 0.5 -0.2"), PhotometricOutline::Ellipse, five, three, two,
                      L"an ellipsoid (since 2002 a lying cylinder)");
        assertOpening(openingOf(version, "2 0.3 0.5 0"), PhotometricOutline::Rectangle, five, three, Zero<Float>(),
                      L"a rectangle");
      }
      // the same numbers since 2002
      assertOpening(
          openingOf("IESNA:LM-63-2002\r\n", "2 -0.3 0.5 -0.2"), PhotometricOutline::Rectangle, Half<Float>(),
          static_cast<Float>(0.3), static_cast<Float>(0.2), L"a lying cylinder"
      );
      // a circle by its diameter alone is still read as one
      assertOpening(
          openingOf("IESNA:LM-63-2002\r\n", "2 -0.4 0 0"), PhotometricOutline::Ellipse, static_cast<Float>(0.4),
          static_cast<Float>(0.4), Zero<Float>(), L"the older circle in a later file"
      );
    }

    TEST_METHOD(boundsAFlatOpeningsRadiance) {
      // The most the intensity over the cosine to the axis gets, the cosine at least 0.1, within 2 %. Lambertian (the
      // cosine every 5 degrees): 1. The quadrant's C = 90 falls from 1 at 45 degrees to 0 at 90: 1 over cos(45
      // degrees) there, less beyond. Neither sends light behind the opening.
      std::string cosines;
      std::string angles;
      for (auto degrees = 0; degrees <= 90; degrees += 5) {
        angles += std::to_string(degrees) + " ";
        cosines += std::to_string(1000.0 * std::cos(degrees * std::numbers::pi / 180.0)) + " ";
      }
      const auto lambertian = PhotometricProfile::parse(
          "TILT=NONE\n1 1000 1 19 1 1 2 0 0 0\n1 1 100\n" + angles + "\n0\n" + cosines + "\n"
      );
      Assert::IsTrue(lambertian.has_value(), L"reads", LINE_INFO());
      const auto within = [](const Float bound, const Float largest) {
        return bound >= largest * static_cast<Float>(0.98) && bound <= largest * static_cast<Float>(1.001);
      };
      Assert::IsTrue(within(lambertian->openingRadianceBound(), One<Float>()), L"a Lambertian opening", LINE_INFO());
      Assert::IsFalse(lambertian->lightsBehind(), L"nothing behind it", LINE_INFO());

      const auto quadrant = *PhotometricProfile::parse(Quadrant);
      Assert::IsTrue(
          within(quadrant.openingRadianceBound(), std::sqrt(Two<Float>())), L"the peak at 45 degrees", LINE_INFO()
      );
      Assert::IsFalse(quadrant.lightsBehind(), L"nothing behind it", LINE_INFO());

      // light up to 180 degrees from the axis: behind the opening; the most where the cosine reaches its limit, at
      // 84.26 degrees: 10 times (1 - 0.5 * 84.26 / 90)
      const auto around =
          *PhotometricProfile::parse("TILT=NONE\n1 1000 1 3 1 1 2 0 0 0\n1 1 100\n0 90 180\n0\n10 5 2\n");
      Assert::IsTrue(around.lightsBehind(), L"light behind it", LINE_INFO());
      Assert::IsTrue(
          within(around.openingRadianceBound(), static_cast<Float>(5.319)), L"at the grazing limit", LINE_INFO()
      );

      // light within the limit's cosine of the opening's plane, which a flat opening's radiance leaves out
      Assert::IsTrue(around.lightsEdgeOn(), L"light near the plane", LINE_INFO());
      Assert::IsTrue(lambertian->lightsEdgeOn(), L"a Lambertian opening's up to the plane", LINE_INFO());
      const auto narrow =
          *PhotometricProfile::parse("TILT=NONE\n1 1000 1 3 1 1 2 0 0 0\n1 1 100\n0 80 90\n0\n10 0 0\n");
      Assert::IsFalse(narrow.lightsEdgeOn(), L"none beyond 80 degrees", LINE_INFO());
    }

    TEST_METHOD(anOpeningsRadianceIsTheIntensityOverTheCosineToItsAxis) {
      // a light aimed along +x, its profile from 1 along the axis over 0.5 at 90 degrees to 0.2 behind: the radiance
      // of a flat opening across the axis per its peak's, the cosine at least 0.1; times the tilt's factor
      PhotometricLightGeometry light{};
      light.profile = std::make_shared<const PhotometricProfile>(
          *PhotometricProfile::parse("TILT=NONE\n1 1000 1 3 1 1 2 0 0 0\n1 1 100\n0 90 180\n0\n10 5 2\n")
      );
      light.axis = OneX<Float4>();
      light.tangentU = OneY<Float4>();
      light.tangentV = OneZ<Float4>();
      const auto towards = [](const Float degrees) {
        const auto angle = degrees * std::numbers::pi_v<Float> / static_cast<Float>(180);
        const auto across = std::sin(angle);
        return Float4(
            std::cos(angle), across * static_cast<Float>(0.6), across * static_cast<Float>(0.8), Zero<Float>()
        );
      };
      const auto tolerance = static_cast<Float>(1e-4);
      Assert::AreEqual(One<Float>(), light.radianceFactor(towards(Zero<Float>())), tolerance, L"along the axis",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.75) * std::sqrt(Two<Float>()), light.radianceFactor(towards(45)), tolerance,
                       L"45 degrees off it", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(5), light.radianceFactor(towards(90)), static_cast<Float>(1e-3),
                       L"edge-on by the least cosine", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.2), light.radianceFactor(towards(180)), tolerance, L"behind it",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(5.319), light.radianceBound(), static_cast<Float>(0.1), L"its most",
                       LINE_INFO());
      light.tiltFactor = Half<Float>();
      Assert::AreEqual(Half<Float>(), light.radianceFactor(towards(Zero<Float>())), tolerance, L"tilted",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(2.66), light.radianceBound(), static_cast<Float>(0.05), L"tilted, its most",
                       LINE_INFO());
      // a glow shows where the profile sends less, and lights nothing
      light.glow = static_cast<Float>(0.3);
      Assert::AreEqual(static_cast<Float>(0.3), light.shownFactor(towards(180)), tolerance, L"its glow", LINE_INFO());
      Assert::AreEqual(Half<Float>(), light.shownFactor(towards(Zero<Float>())), tolerance, L"its light", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.1), light.radianceFactor(towards(180)), tolerance, L"sent", LINE_INFO());
      PhotometricLightGeometry none{};
      Assert::AreEqual(Zero<Float>(), none.radianceFactor(OneX<Float4>()), L"without a profile", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), none.radianceBound(), L"without a profile, its most", LINE_INFO());
    }

    TEST_METHOD(readsTheCandelaTablePerItsPeak) {
      const auto profile = PhotometricProfile::parse(Quadrant);
      Assert::IsTrue(profile.has_value(), L"reads", LINE_INFO());
      Assert::AreEqual(ASizeT{3}, profile->vertical().size(), L"vertical angles", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), at(*profile, Zero<Float>(), Zero<Float>()), static_cast<Float>(1e-5), L"the peak at the nadir",
          LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), at(*profile, static_cast<Float>(45), static_cast<Float>(90)), static_cast<Float>(1e-5),
          L"the peak in C = 90", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), at(*profile, static_cast<Float>(45), Zero<Float>()), static_cast<Float>(1e-5),
          L"half of it in C = 0", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), at(*profile, static_cast<Float>(90), static_cast<Float>(45)), static_cast<Float>(1e-5),
          L"none at the horizon", LINE_INFO()
      );
    }

    TEST_METHOD(interpolatesBetweenItsAnglesAndMirrorsItsSymmetry) {
      const auto profile = *PhotometricProfile::parse(Quadrant);
      // half way from 0 to 45 degrees in C = 0: (1 + 0.5) / 2; half way between the planes at 45 degrees
      Assert::AreEqual(
          static_cast<Float>(0.75), at(profile, static_cast<Float>(22.5), Zero<Float>()), static_cast<Float>(1e-4),
          L"along gamma", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), at(profile, static_cast<Float>(45), static_cast<Float>(45)),
          static_cast<Float>(1e-4), L"along C", LINE_INFO()
      );
      // both vertical planes symmetric: C = 180 as C = 0, 270 as 90, 135 as 45
      Assert::AreEqual(
          at(profile, static_cast<Float>(30), Zero<Float>()),
          at(profile, static_cast<Float>(30), static_cast<Float>(180)), static_cast<Float>(1e-5), L"C 180", LINE_INFO()
      );
      Assert::AreEqual(
          at(profile, static_cast<Float>(30), static_cast<Float>(90)),
          at(profile, static_cast<Float>(30), static_cast<Float>(270)), static_cast<Float>(1e-5), L"C 270", LINE_INFO()
      );
      Assert::AreEqual(
          at(profile, static_cast<Float>(30), static_cast<Float>(45)),
          at(profile, static_cast<Float>(30), static_cast<Float>(135)), static_cast<Float>(1e-5), L"C 135", LINE_INFO()
      );
      // beyond the listed vertical angles: none
      Assert::AreEqual(
          Zero<Float>(), at(profile, static_cast<Float>(120), Zero<Float>()), Zero<Float>(), L"above", LINE_INFO()
      );
    }

    TEST_METHOD(oneHorizontalAngleIsRotationallySymmetric) {
      const auto profile = *PhotometricProfile::parse(
          "IESNA:LM-63-1995\nTILT=INCLUDE\n1\n2\n0 90\n1 1\n1 1000 1 2 1 1 2 0 0 0\n1 1 100\n0 90\n0\n10 4\n"
      );
      Assert::AreEqual(
          One<Float>(), at(profile, Zero<Float>(), Zero<Float>()), static_cast<Float>(1e-5), L"its peak", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.7), at(profile, static_cast<Float>(45), static_cast<Float>(123)),
          static_cast<Float>(1e-5), L"any C", LINE_INFO()
      );
    }

    TEST_METHOD(horizontalAnglesFrom90To270MirrorAtTheirPlane) {
      const auto profile = *PhotometricProfile::parse(
          "TILT=NONE\n1 1000 1 2 3 1 2 0 0 0\n1 1 100\n0 90\n90 180 270\n10 2 10 4 10 8\n"
      );
      Assert::AreEqual(
          static_cast<Float>(0.4), at(profile, static_cast<Float>(90), static_cast<Float>(180)),
          static_cast<Float>(1e-5), L"C 180", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.4), at(profile, static_cast<Float>(90), Zero<Float>()), static_cast<Float>(1e-4),
          L"C 0 as C 180", LINE_INFO()
      );
      Assert::AreEqual(
          at(profile, static_cast<Float>(90), static_cast<Float>(135)),
          at(profile, static_cast<Float>(90), static_cast<Float>(45)), static_cast<Float>(1e-5), L"C 45 as C 135",
          LINE_INFO()
      );
      Assert::AreEqual(
          at(profile, static_cast<Float>(90), static_cast<Float>(225)),
          at(profile, static_cast<Float>(90), static_cast<Float>(315)), static_cast<Float>(1e-5), L"C 315 as C 225",
          LINE_INFO()
      );
    }

    // The intensity in the direction towards the right and up as the beam goes, per the axis, as a light aimed along -z
    // with its tangents to the left (-x) and up (y) sends it
    static Float towards(const PhotometricProfile &profile, const Float right, const Float up) {
      PhotometricLightGeometry light{};
      light.axis = -OneZ<Float4>();
      light.tangentU = -OneX<Float4>();
      light.tangentV = OneY<Float4>();
      light.setProfile(std::make_shared<const PhotometricProfile>(profile));
      return light.factor(normalize3(Float4(right, up, NegativeOne<Float>(), Zero<Float>())));
    }

    static Float tangent(const Float degrees) {
      return std::tan(degrees * std::numbers::pi_v<Float> / static_cast<Float>(180));
    }

    TEST_METHOD(typeBTurnsItsPlanesAboutTheLineAcrossTheBeam) {
      // vertical angles -20, 0, 40, the horizontal ones 0 and 30 (both sides alike): 10, 100, 50 on the axis's plane,
      // 5, 60, 20 at 30 degrees
      const auto profile = *PhotometricProfile::parse(
          "TILT=NONE\n1 1000 1 3 2 2 2 0 0 0\n1 1 100\n-20 0 40\n0 30\n10 100 50\n5 60 20\n"
      );
      Assert::IsTrue(profile.type() == PhotometryType::B, L"type B", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), towards(profile, Zero<Float>(), Zero<Float>()), static_cast<Float>(1e-5), L"the axis",
          LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), towards(profile, Zero<Float>(), tangent(static_cast<Float>(40))), static_cast<Float>(1e-4),
          L"40 up", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.1), towards(profile, Zero<Float>(), -tangent(static_cast<Float>(20))),
          static_cast<Float>(1e-4), L"20 down", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), towards(profile, Zero<Float>(), -tangent(static_cast<Float>(21))), Zero<Float>(),
          L"beyond its angles", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.6), towards(profile, tangent(static_cast<Float>(30)), Zero<Float>()),
          static_cast<Float>(1e-4), L"30 to the right", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.6), towards(profile, -tangent(static_cast<Float>(30)), Zero<Float>()),
          static_cast<Float>(1e-4), L"30 to the left", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), towards(profile, tangent(static_cast<Float>(31)), Zero<Float>()), Zero<Float>(),
          L"beyond the sides", LINE_INFO()
      );
      // the plane at 40 degrees up, 30 degrees along it: the side sin 30, the rest in the plane
      Assert::AreEqual(
          static_cast<Float>(0.2),
          towards(
              profile,
              tangent(static_cast<Float>(30))
                  / std::cos(static_cast<Float>(40) * std::numbers::pi_v<Float> / static_cast<Float>(180)),
              tangent(static_cast<Float>(40))
          ),
          static_cast<Float>(1e-4), L"both", LINE_INFO()
      );
    }

    TEST_METHOD(typeATurnsItsPlanesAboutTheUprightLine) {
      // the horizontal angles -10 (to the left), 0, 30, the vertical ones 0 and 20 (up and down alike)
      const auto profile = *PhotometricProfile::parse(
          "TILT=NONE\n1 1000 1 2 3 3 2 0 0 0\n1 1 100\n0 20\n-10 0 30\n20 10\n100 70\n60 30\n"
      );
      Assert::IsTrue(profile.type() == PhotometryType::A, L"type A", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.2), towards(profile, -tangent(static_cast<Float>(10)), Zero<Float>()),
          static_cast<Float>(1e-4), L"10 to the left", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.6), towards(profile, tangent(static_cast<Float>(30)), Zero<Float>()),
          static_cast<Float>(1e-4), L"30 to the right", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.7), towards(profile, Zero<Float>(), tangent(static_cast<Float>(20))),
          static_cast<Float>(1e-4), L"20 up", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.7), towards(profile, Zero<Float>(), -tangent(static_cast<Float>(20))),
          static_cast<Float>(1e-4), L"20 down", LINE_INFO()
      );
      // the plane at 30 degrees to the right, 20 degrees up in it
      Assert::AreEqual(
          static_cast<Float>(0.3),
          towards(
              profile, tangent(static_cast<Float>(30)),
              tangent(static_cast<Float>(20))
                  / std::cos(static_cast<Float>(30) * std::numbers::pi_v<Float> / static_cast<Float>(180))
          ),
          static_cast<Float>(1e-4), L"both", LINE_INFO()
      );
    }

    TEST_METHOD(theLampDimsWithTheLuminairesTilt) {
      constexpr auto Table = "1 1000 1 2 1 1 2 0 0 0\n1 1 100\n0 180\n0\n10 10\n";
      const auto included = PhotometricProfile::parse(std::string{"TILT=INCLUDE\n1\n3\n0 45 90\n1 0.9 0.5\n"} + Table);
      Assert::AreEqual(
          One<Float>(), included->tiltFactor(Zero<Float>()), static_cast<Float>(1e-6), L"straight down", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.95), included->tiltFactor(static_cast<Float>(22.5)), static_cast<Float>(1e-6),
          L"between its angles", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), included->tiltFactor(static_cast<Float>(90)), static_cast<Float>(1e-6), L"level", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.9), included->tiltFactor(static_cast<Float>(135)), static_cast<Float>(1e-6),
          L"upwards as downwards", LINE_INFO()
      );

      // a file of its own, by the name the profile gives
      std::string asked;
      const auto text = std::string{"TILT=lamp.tlt \r\n"} + Table;
      const auto separate = PhotometricProfile::parse(text, [&asked](const std::string_view name) {
        asked = name;
        return std::optional<std::string>{"1\n2\n0 180\n1 0.6\n"};
      });
      Assert::AreEqual(std::string{"lamp.tlt"}, asked, L"its name", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.8), separate->tiltFactor(static_cast<Float>(90)), static_cast<Float>(1e-6),
          L"its factor", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.6), separate->tiltFactor(static_cast<Float>(180)), static_cast<Float>(1e-6),
          L"upwards as listed", LINE_INFO()
      );
      const auto missing =
          PhotometricProfile::parse(text, [](std::string_view) { return std::optional<std::string>{}; });
      Assert::AreEqual(One<Float>(), missing->tiltFactor(static_cast<Float>(90)), L"without the file", LINE_INFO());

      // the light takes the factor of its axis
      PhotometricLightGeometry light{};
      light.axis = normalize3(Float4(One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()));
      light.setProfile(std::make_shared<const PhotometricProfile>(*included));
      Assert::AreEqual(
          static_cast<Float>(0.9), light.factor(light.axis), static_cast<Float>(1e-5), L"aimed 45 degrees up",
          LINE_INFO()
      );
    }

    TEST_METHOD(rejectsWhatItCantRead) {
      Assert::IsFalse(PhotometricProfile::parse("no tilt").has_value(), L"no TILT", LINE_INFO());
      Assert::IsFalse(PhotometricProfile::parse("TILT=lamp.tlt\n").has_value(), L"nothing after it", LINE_INFO());
      Assert::IsFalse(
          PhotometricProfile::parse("TILT=NONE\n1 1000 1 2 1 4 2 0 0 0\n1 1 100\n0 90\n0\n10 4\n").has_value(),
          L"no such type", LINE_INFO()
      );
      Assert::IsFalse(
          PhotometricProfile::parse("TILT=NONE\n1 1000 1 -2 1e9 1 2 0 0 0\n1 1 100\n0 90\n0\n10 4\n").has_value(),
          L"impossible counts", LINE_INFO()
      );
      Assert::IsFalse(PhotometricProfile::parse("TILT=INCLUDE\n1\n2\n0 90\n1\n").has_value(), L"too little tilt data",
                      LINE_INFO());
      Assert::IsFalse(PhotometricProfile::parse("TILT=NONE\n1 1000 1 2 1 1 2 0 0 0\n1 1 100\n0 90\n0\n10\n").has_value(),
                      L"too few values", LINE_INFO());
    }

    TEST_METHOD(rejectsNumbersThatCantBeAndTellsWhy) {
      // a small table with one of its values replaced
      const auto parsed = [](const std::string &type, const std::string &angle, const std::string &candela) {
        return PhotometricProfile::parse(
            "TILT=NONE\n1 1000 1 3 1 " + type + " 2 0 0 0\n1 1 100\n0 45 " + angle + "\n0\n10 5 " + candela + "\n"
        );
      };
      Assert::IsTrue(parsed("1", "90", "2").has_value(), L"as it should be", LINE_INFO());
      for (const std::string value : {"nan", "inf", "-inf", "1e999"}) {
        Assert::IsFalse(parsed("1", value, "2").has_value(), L"an angle", LINE_INFO());
        Assert::IsFalse(parsed("1", "90", value).has_value(), L"an intensity", LINE_INFO());
        Assert::IsFalse(parsed(value, "90", "2").has_value(), L"the type", LINE_INFO());
      }
      Assert::IsFalse(parsed("1", "1e30", "2").has_value(), L"an angle beyond a turn", LINE_INFO());
      Assert::IsFalse(parsed("1.5", "90", "2").has_value(), L"a type between two", LINE_INFO());
      Assert::IsFalse(parsed("1e20", "90", "2").has_value(), L"a type beyond any", LINE_INFO());
      Assert::IsTrue(parsed("4", "90", "2").error().contains("type"), L"the reason", LINE_INFO());
      Assert::IsTrue(parsed("1", "30", "2").error().contains("angles"), L"the reason", LINE_INFO());
      Assert::IsTrue(PhotometricProfile::parse("no tilt").error().contains("TILT"), L"the reason", LINE_INFO());
    }

    TEST_METHOD(theLightsFrameTurnsItsProfile) {
      // aimed down, C = 0 along x: the direction 45 degrees off the nadir towards +z is C = 90
      PhotometricLightGeometry light{};
      light.profile = std::make_shared<const PhotometricProfile>(*PhotometricProfile::parse(Quadrant));
      const auto direction = normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), One<Float>(), Zero<Float>()));
      Assert::AreEqual(
          One<Float>(), light.factor(direction), static_cast<Float>(1e-5), L"C 90 at 45 degrees", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(),
          light.factor(normalize3(Float4(One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()))),
          static_cast<Float>(1e-5), L"C 0 at 45 degrees", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), PhotometricLightGeometry{}.factor(direction), L"without a profile", LINE_INFO());
    }
  };
}
