#include "lobe_checks.h"

#include <array>

namespace shading::test {
  TEST_CLASS(GGXRefractionLobeTest) {
    [[nodiscard]] static Float4 normal() {
      return normalize3(Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(-0.2), Zero<Float>()));
    }

    [[nodiscard]] static Float4 view() {
      return normalize3(Float4(static_cast<Float>(0.5), One<Float>(), static_cast<Float>(0.3), Zero<Float>()));
    }

    // refracted to below the surface (a total reflection's direction is the zero vector)
    [[nodiscard]] static bool belowTheSurface(const Float4 &direction, const Float density) {
      return density > Zero<Float>() && dot3(direction, normal()) < static_cast<Float>(-0.05);
    }

  public:
    TEST_METHOD(samplesMatchTheValueAndTheDensity) {
      // into glass and out of it
      for (const auto eta : std::array{static_cast<Float>(1 / 1.5), static_cast<Float>(1.5)}) {
        for (const auto alpha : std::array{static_cast<Float>(0.1), static_cast<Float>(0.4)}) {
          const auto lobe = GGXRefractionLobe(normal(), view(), alpha, eta);
          assertSamplesMatchTheLobe(lobe, static_cast<Float>(5e-3), L"GGX refraction", belowTheSurface);
        }
      }
    }

    TEST_METHOD(intoTheDenserMediumEveryMicrofacetRefracts) {
      const auto lobe = GGXRefractionLobe(normal(), view(), static_cast<Float>(0.3), static_cast<Float>(1 / 1.5));
      Assert::AreEqual(
          One<Float>(), densityIntegral(lobe, normal()), static_cast<Float>(0.03), L"integral", LINE_INFO()
      );
    }

    TEST_METHOD(outOfTheDenserMediumSomeReflectTotally) {
      // a view at 37 degrees inside glass, whose critical angle is 42 degrees: the rough surface's microfacets
      // reflect a part of it totally
      const auto V = normalize3(normal() + tangentFrame(normal()).row0 * static_cast<Float>(0.75));
      const auto lobe = GGXRefractionLobe(normal(), V, static_cast<Float>(0.3), static_cast<Float>(1.5));
      const auto integral = densityIntegral(lobe, normal());
      Assert::IsTrue(integral > static_cast<Float>(0.2), L"some refract", LINE_INFO());
      Assert::IsTrue(integral < static_cast<Float>(0.9), L"some reflect totally", LINE_INFO());
    }

    TEST_METHOD(nothingRefractsToTheViewersSide) {
      const auto lobe = GGXRefractionLobe(normal(), view(), static_cast<Float>(0.4), static_cast<Float>(1 / 1.5));
      const auto direction = Float3x8(convert<Float3>(normal()));
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.evaluate(direction)), L"value", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.density(direction)), L"density", LINE_INFO());
    }
  };
}
