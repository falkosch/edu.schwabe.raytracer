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

  public:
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
