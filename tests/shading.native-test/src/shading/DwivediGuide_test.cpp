#include "shading_tests.h"

#include <array>

namespace shading::test {
  TEST_CLASS(DwivediGuideTest) {
    [[nodiscard]] static Float lane0(const Float8 &values) {
      alignas(YMM_ALIGNMENT) Float lanes[Float8::SIZE];
      store(values, lanes);
      return lanes[0];
    }

  public:
    TEST_METHOD(theDiffusionLengthSolvesTheDispersionRelation) {
      // nu is the root of 1 = (alpha nu / 2) ln((nu + 1) / (nu - 1)); the fit is within 2 % of it
      for (const auto albedo : std::array{static_cast<Float>(0.3), Half<Float>(), static_cast<Float>(0.8), static_cast<Float>(0.95)}) {
        const auto medium = RandomWalkMedium(Float8(albedo), One<Float8>(), Zero<Float>());
        const auto guide = DwivediGuide(medium);
        const auto alpha = lane0(medium.sigmaS / medium.sigmaT);
        const auto nu = lane0(guide.lengths);
        Assert::IsTrue(nu > One<Float>(), L"longer than a mean free path", LINE_INFO());
        Assert::AreEqual(
            One<Float>(), alpha * nu * Half<Float>() * lane0(guide.logs), static_cast<Float>(0.02), L"dispersion",
            LINE_INFO()
        );
      }
    }

    TEST_METHOD(cosinesPreferTheAxis) {
      const auto medium = RandomWalkMedium(Float8(Half<Float>()), One<Float8>(), Zero<Float>());
      const auto guide = DwivediGuide(medium);
      Assert::AreEqual(NegativeOne<Float>(), guide.sampleCosine(0, Zero<Float>()), static_cast<Float>(1e-5), L"from", LINE_INFO());
      Assert::AreEqual(One<Float>(), guide.sampleCosine(0, One<Float>()), static_cast<Float>(1e-4), L"to", LINE_INFO());
      Assert::IsTrue(guide.sampleCosine(0, Half<Float>()) > Zero<Float>(), L"the median lies along the axis", LINE_INFO());
    }

    TEST_METHOD(theDensityIntegratesToOne) {
      // over the directions (by the cosine, all the way around) and the distances to a scattering
      const auto medium = RandomWalkMedium(Float8(static_cast<Float>(0.7)), Float8(Half<Float>()), Zero<Float>());
      const auto guide = DwivediGuide(medium);
      constexpr ASizeT CosineSteps = 400;
      constexpr ASizeT DistanceSteps = 4000;
      const auto reach = static_cast<Float>(80);
      auto sum = 0.0;
      for (ASizeT i = 0; i < CosineSteps; ++i) {
        const auto cosine = (static_cast<Float>(i) + Half<Float>()) * Two<Float>() / static_cast<Float>(CosineSteps) - One<Float>();
        for (ASizeT j = 0; j < DistanceSteps; ++j) {
          const auto distance = (static_cast<Float>(j) + Half<Float>()) * reach / static_cast<Float>(DistanceSteps);
          sum += static_cast<double>(lane0(guide.density(cosine, distance, true)));
        }
      }
      const auto cell = 2.0 / CosineSteps * static_cast<double>(reach) / DistanceSteps * 2.0 * 3.14159265358979;
      Assert::AreEqual(1.0, sum * cell, 0.01, L"integral", LINE_INFO());
    }

    TEST_METHOD(stepsAlongTheAxisAreLonger) {
      const auto medium = RandomWalkMedium(Float8(static_cast<Float>(0.7)), Float8(Half<Float>()), Zero<Float>());
      const auto guide = DwivediGuide(medium);
      const auto sigmaT = Two<Float>();
      Assert::IsTrue(guide.extinction(0, One<Float>()) < sigmaT, L"along", LINE_INFO());
      Assert::IsTrue(guide.extinction(0, One<Float>()) > Zero<Float>(), L"finite", LINE_INFO());
      Assert::AreEqual(sigmaT, guide.extinction(0, Zero<Float>()), static_cast<Float>(1e-5), L"across", LINE_INFO());
      Assert::IsTrue(guide.extinction(0, NegativeOne<Float>()) > sigmaT, L"against", LINE_INFO());
      Assert::AreEqual(
          sigmaT / lane0(guide.lengths), guide.slowestDecay(), static_cast<Float>(1e-5), L"decay", LINE_INFO()
      );
    }

    TEST_METHOD(aMediumThatScattersNothingHasNoDecay) {
      const auto guide = DwivediGuide(RandomWalkMedium(Float8(Half<Float>()), Zero<Float8>(), Zero<Float>()));
      Assert::IsFalse(guide.slowestDecay() < std::numeric_limits<Float>::infinity(), L"no rate", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), lane0(guide.density(Half<Float>(), One<Float>(), true)), L"no density", LINE_INFO());
    }
  };
}
