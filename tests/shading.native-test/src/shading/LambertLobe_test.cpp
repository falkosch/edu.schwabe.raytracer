#include "lobe_checks.h"

namespace shading::test {
  TEST_CLASS(LambertLobeTest) {
    [[nodiscard]] static Float4 normal() {
      return normalize3(Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(-0.2), Zero<Float>()));
    }

  public:
    TEST_METHOD(densityIntegratesToOne) {
      const auto lobe = LambertLobe(normal());
      Assert::AreEqual(One<Float>(), densityIntegral(lobe, normal()), static_cast<Float>(1e-3), L"integral", LINE_INFO());
    }

    TEST_METHOD(samplesMatchTheValueAndTheDensity) {
      const auto lobe = LambertLobe(normal());
      assertSamplesMatchTheLobe(lobe, static_cast<Float>(1e-4), L"Lambert", anyDirection);
    }

    TEST_METHOD(meanCosineIsTwoThirds) {
      const auto lobe = LambertLobe(normal());
      Assert::AreEqual(
          static_cast<Float>(2.0 / 3.0), meanSampledCosine(lobe, normal()), static_cast<Float>(2e-3), L"mean cosine",
          LINE_INFO()
      );
    }

    TEST_METHOD(theValueIsOnePerPiWhateverTheLightsSize) {
      const auto lobe = LambertLobe(normal());
      const auto above = Float3x8(convert<Float3>(normal()));
      Assert::AreEqual(
          ReciprocalPi<Float>(), firstLane(lobe.value(above, Half<Float>())), static_cast<Float>(1e-6), L"value",
          LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), lobe.spreadNormalization(Half<Float>()), L"normalization", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), firstLane(lobe.value(Float3x8(convert<Float3>(-normal())), Zero<Float>())), L"below",
          LINE_INFO()
      );
    }

    TEST_METHOD(nothingFromBelowTheSurface) {
      const auto lobe = LambertLobe(normal());
      const auto below = Float3x8(convert<Float3>(-normal()));
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.evaluate(below)), L"value", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.density(below)), L"density", LINE_INFO());
    }

    TEST_METHOD(aroundTheOppositeNormalItIsTheTransmission) {
      // a thin translucent surface: the same lobe on the far side
      const auto lobe = LambertLobe(-normal());
      Assert::AreEqual(
          static_cast<Float>(-2.0 / 3.0), meanSampledCosine(lobe, normal()), static_cast<Float>(2e-3), L"mean cosine",
          LINE_INFO()
      );
    }
  };
}
