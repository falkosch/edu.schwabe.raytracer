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

    TEST_METHOD(theValueIsTheLobeWithoutTheCosine) {
      const auto alpha = static_cast<Float>(0.4);
      const auto lobe = GGXReflectionLobe(normal(), view(), alpha);
      Float8 xiX, xiY;
      sequencePoints2D(sequenceOffset2D(5u), 0, xiX, xiY);
      const auto directions = lobe.sample(xiX, xiY).directions;
      const auto NoL = max(dot(directions, convert<Float3>(normal())), Zero<Float8>());
      const auto difference = abs(lobe.value(directions, Zero<Float>()) * NoL - lobe.evaluate(directions));
      Assert::AreEqual(Zero<Float>(), firstLane(difference), static_cast<Float>(1e-6), L"value", LINE_INFO());
      Assert::AreEqual(One<Float>(), lobe.spreadNormalization(Zero<Float>()), L"no spread", LINE_INFO());
    }

    TEST_METHOD(aLightsSizeWidensTheLobe) {
      // Karis 2013: alpha plus half the sine of the light's angular radius, the energy kept by the alphas' ratio
      const auto alpha = static_cast<Float>(0.2);
      const auto spread = static_cast<Float>(0.3);
      const auto lobe = GGXReflectionLobe(normal(), view(), alpha);
      const auto wide = GGXReflectionLobe(normal(), view(), static_cast<Float>(0.35));
      const auto mirrored = Float3x8(convert<Float3>(reflect(-view(), normal())));
      Assert::AreEqual(
          firstLane(wide.value(mirrored, Zero<Float>())), firstLane(lobe.value(mirrored, spread)),
          static_cast<Float>(1e-5), L"widened", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.2 * 0.2 / (0.35 * 0.35)), lobe.spreadNormalization(spread), static_cast<Float>(1e-6),
          L"normalization", LINE_INFO()
      );
      Assert::IsTrue(
          firstLane(lobe.value(mirrored, spread)) < firstLane(lobe.value(mirrored, Zero<Float>())), L"lower peak",
          LINE_INFO()
      );
      // at most 1
      Assert::AreEqual(
          alpha * alpha, lobe.spreadNormalization(static_cast<Float>(4)), static_cast<Float>(1e-6), L"capped",
          LINE_INFO()
      );
    }

    TEST_METHOD(aViewFromBelowReflectsNothing) {
      const auto lobe = GGXReflectionLobe(normal(), -view(), static_cast<Float>(0.4));
      const auto direction = Float3x8(convert<Float3>(normal()));
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.evaluate(direction)), L"value", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.density(direction)), L"density", LINE_INFO());
    }
  };
}
