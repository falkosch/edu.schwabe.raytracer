#include "raytracing_tests.h"

#include <raytracing/shading/PhotometricLightGeometry.h>
#include <raytracing/shading/PhotometricProfile.h>

#include <cmath>
#include <memory>
#include <numbers>

namespace raytracer::test {
  TEST_CLASS(PhotometricProfileTest) {
    // A profile of type C: vertical angles 0, 45, 90, horizontal 0 and 90 (both vertical planes symmetric): 100, 50,
    // 0 in C = 0, 100, 100, 0 in C = 90 (the nadir alike in every plane); the multiplier 2 cancels
    static constexpr auto Quadrant = "IESNA:LM-63-2002\r\n[TEST] quadrant\r\nTILT=NONE\r\n"
                                     "1 1000 2 3 2 1 2 0 0 0\r\n1 1 100\r\n0 45 90\r\n0 90\r\n100 50 0\r\n100 100 0\r\n";

    // The intensity in the direction at gamma from the nadir and C around it, in degrees
    static Float at(const PhotometricProfile &profile, const Float gamma, const Float c) {
      const auto g = gamma * std::numbers::pi_v<Float> / 180.0f;
      const auto h = c * std::numbers::pi_v<Float> / 180.0f;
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
      Assert::AreEqual(1.0f, at(*profile, 0.0f, 0.0f), 1e-5f, L"the peak at the nadir", LINE_INFO());
      Assert::AreEqual(1.0f, at(*profile, 45.0f, 90.0f), 1e-5f, L"the peak in C = 90", LINE_INFO());
      Assert::AreEqual(0.5f, at(*profile, 45.0f, 0.0f), 1e-5f, L"half of it in C = 0", LINE_INFO());
      Assert::AreEqual(0.0f, at(*profile, 90.0f, 45.0f), 1e-5f, L"none at the horizon", LINE_INFO());
    }

    TEST_METHOD(interpolatesBetweenItsAnglesAndMirrorsItsSymmetry) {
      const auto profile = *PhotometricProfile::parse(Quadrant);
      // half way from 0 to 45 degrees in C = 0: (1 + 0.5) / 2; half way between the planes at 45 degrees
      Assert::AreEqual(0.75f, at(profile, 22.5f, 0.0f), 1e-4f, L"along gamma", LINE_INFO());
      Assert::AreEqual(0.75f, at(profile, 45.0f, 45.0f), 1e-4f, L"along C", LINE_INFO());
      // both vertical planes symmetric: C = 180 as C = 0, 270 as 90, 135 as 45
      Assert::AreEqual(at(profile, 30.0f, 0.0f), at(profile, 30.0f, 180.0f), 1e-5f, L"C 180", LINE_INFO());
      Assert::AreEqual(at(profile, 30.0f, 90.0f), at(profile, 30.0f, 270.0f), 1e-5f, L"C 270", LINE_INFO());
      Assert::AreEqual(at(profile, 30.0f, 45.0f), at(profile, 30.0f, 135.0f), 1e-5f, L"C 135", LINE_INFO());
      // beyond the listed vertical angles: none
      Assert::AreEqual(0.0f, at(profile, 120.0f, 0.0f), 0.0f, L"above", LINE_INFO());
    }

    TEST_METHOD(oneHorizontalAngleIsRotationallySymmetric) {
      const auto profile = *PhotometricProfile::parse(
          "IESNA:LM-63-1995\nTILT=INCLUDE\n1\n2\n0 90\n1 1\n1 1000 1 2 1 1 2 0 0 0\n1 1 100\n0 90\n0\n10 4\n"
      );
      Assert::AreEqual(1.0f, at(profile, 0.0f, 0.0f), 1e-5f, L"its peak", LINE_INFO());
      Assert::AreEqual(0.7f, at(profile, 45.0f, 123.0f), 1e-5f, L"any C", LINE_INFO());
    }

    TEST_METHOD(rejectsWhatItCantRead) {
      Assert::IsFalse(PhotometricProfile::parse("no tilt").has_value(), L"no TILT", LINE_INFO());
      Assert::IsFalse(PhotometricProfile::parse("TILT=lamp.tlt\n").has_value(), L"a tilt file", LINE_INFO());
      Assert::IsFalse(
          PhotometricProfile::parse("TILT=NONE\n1 1000 1 2 1 2 2 0 0 0\n1 1 100\n0 90\n0\n10 4\n").has_value(),
          L"type B", LINE_INFO()
      );
      Assert::IsFalse(PhotometricProfile::parse("TILT=NONE\n1 1000 1 2 1 1 2 0 0 0\n1 1 100\n0 90\n0\n10\n").has_value(),
                      L"too few values", LINE_INFO());
    }

    TEST_METHOD(theLightsFrameTurnsItsProfile) {
      // aimed down, C = 0 along x: the direction 45 degrees off the nadir towards +z is C = 90
      PhotometricLightGeometry light{};
      light.profile = std::make_shared<const PhotometricProfile>(*PhotometricProfile::parse(Quadrant));
      const auto direction = normalize3(Float4(0.0f, -1.0f, 1.0f, 0.0f));
      Assert::AreEqual(1.0f, light.factor(direction), 1e-5f, L"C 90 at 45 degrees", LINE_INFO());
      Assert::AreEqual(0.5f, light.factor(normalize3(Float4(1.0f, -1.0f, 0.0f, 0.0f))), 1e-5f, L"C 0 at 45 degrees",
                       LINE_INFO());
      Assert::AreEqual(0.0f, PhotometricLightGeometry{}.factor(direction), L"without a profile", LINE_INFO());
    }
  };
}
