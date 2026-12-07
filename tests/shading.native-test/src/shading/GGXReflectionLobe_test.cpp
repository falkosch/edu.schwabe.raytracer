#include "lobe_checks.h"

#include <array>

namespace shading::test {
  TEST_CLASS(GGXReflectionLobeTest) {
    [[nodiscard]] static Float4 normal() {
      return normalize3(Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(-0.2), Zero<Float>()));
    }

    [[nodiscard]] static Float4 view() {
      return normalize3(Float4(static_cast<Float>(0.5), One<Float>(), static_cast<Float>(0.3), Zero<Float>()));
    }

    // the lobe has a value only above the surface
    [[nodiscard]] static bool aboveTheSurface(const Float4 &direction, const Float density) {
      return density > Zero<Float>() && dot3(direction, normal()) > static_cast<Float>(0.05);
    }

  public:
    TEST_METHOD(densityIntegratesToOne) {
      // the directions below the surface have a density too
      for (const auto alpha : std::array{static_cast<Float>(0.3), static_cast<Float>(0.6), One<Float>()}) {
        const auto lobe = GGXReflectionLobe(normal(), view(), alpha);
        Assert::AreEqual(
            One<Float>(), densityIntegral(lobe, normal()), static_cast<Float>(0.02), L"integral", LINE_INFO()
        );
      }
    }

    TEST_METHOD(samplesMatchTheValueAndTheDensity) {
      for (const auto alpha : std::array{static_cast<Float>(0.1), static_cast<Float>(0.4), One<Float>()}) {
        const auto lobe = GGXReflectionLobe(normal(), view(), alpha);
        assertSamplesMatchTheLobe(lobe, static_cast<Float>(2e-3), L"GGX reflection", aboveTheSurface);
      }
    }

    TEST_METHOD(weightsAreTheMaskingPerTheViewsMasking) {
      const auto alpha = static_cast<Float>(0.4);
      const auto lobe = GGXReflectionLobe(normal(), view(), alpha);
      const auto NoV = dot3(normal(), view());
      Assert::AreEqual(NoV, lobe.viewCosine(), static_cast<Float>(1e-6), L"view cosine", LINE_INFO());
      Assert::AreEqual(smithG1(NoV, alpha), lobe.viewMasking(), static_cast<Float>(1e-6), L"masking", LINE_INFO());
      Float8 xiX, xiY;
      sequencePoints2D(sequenceOffset2D(3u), 0, xiX, xiY);
      const auto samples = lobe.sample(xiX, xiY);
      const auto NoL = dot(samples.directions, convert<Float3>(normal()));
      const auto expected = ggxG_smith(NoV, NoL, alpha) / Float8(smithG1(NoV, alpha));
      Assert::AreEqual(Zero<Float>(), firstLane(abs(samples.weights - expected)), static_cast<Float>(1e-6), L"weight", LINE_INFO());
    }

    TEST_METHOD(aViewFromBelowReflectsNothing) {
      const auto lobe = GGXReflectionLobe(normal(), -view(), static_cast<Float>(0.4));
      const auto direction = Float3x8(convert<Float3>(normal()));
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.evaluate(direction)), L"value", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.density(direction)), L"density", LINE_INFO());
    }
  };
}
