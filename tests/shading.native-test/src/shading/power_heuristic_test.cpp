#include "shading_tests.h"

#include <array>

namespace shading::test {
  TEST_CLASS(PowerHeuristicTest) {
  public:
    TEST_METHOD(theWeightsOfBothStrategiesSumToOne) {
      struct Case {
        Float samples, pdf, otherSamples, otherPdf;
      };
      for (const auto &c :
           {Case{16, static_cast<Float>(0.3), 4, static_cast<Float>(2.5)},
            Case{1, static_cast<Float>(100), 16, static_cast<Float>(0.01)}, Case{4, One<Float>(), 4, One<Float>()}}) {
        const auto weight = powerHeuristic(c.samples, c.pdf, c.otherSamples, c.otherPdf);
        const auto other = powerHeuristic(c.otherSamples, c.otherPdf, c.samples, c.pdf);
        Assert::AreEqual(One<Float>(), weight + other, static_cast<Float>(1e-6), L"the weights sum to 1", LINE_INFO());
      }
    }

    TEST_METHOD(theWeightIsThePowerHeuristic) {
      // (n p)^2 / ((n p)^2 + (m q)^2): 16 * 0.5 = 8 against 4 * 1 = 4 gives 64 / 80
      Assert::AreEqual(
          static_cast<Float>(0.8), powerHeuristic(16, Half<Float>(), 4, One<Float>()), static_cast<Float>(1e-6),
          L"power heuristic", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), powerHeuristic(4, One<Float>(), 4, One<Float>()), static_cast<Float>(1e-6),
          L"equal strategies", LINE_INFO()
      );
    }

    TEST_METHOD(aStrategyAloneGetsTheWholeWeight) {
      Assert::AreEqual(
          One<Float>(), powerHeuristic(4, static_cast<Float>(0.7), 16, Zero<Float>()),
          L"the other doesn't sample there", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), powerHeuristic(4, static_cast<Float>(0.7), 0, static_cast<Float>(3)),
          L"the other has no samples", LINE_INFO()
      );
    }

    TEST_METHOD(noDensityGetsNoWeight) {
      Assert::AreEqual(
          Zero<Float>(), powerHeuristic(16, Zero<Float>(), 4, One<Float>()), L"doesn't sample there", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), powerHeuristic(16, Zero<Float>(), 4, Zero<Float>()), L"neither does", LINE_INFO()
      );
    }

    TEST_METHOD(laneWeightsMatchTheScalarOnes) {
      alignas(YMM_ALIGNMENT) const auto pdfs = std::array{
          Zero<Float>(), static_cast<Float>(0.1), One<Float>(), static_cast<Float>(3), Zero<Float>(),
          static_cast<Float>(20), Half<Float>(), Two<Float>()
      };
      alignas(YMM_ALIGNMENT) const auto otherPdfs = std::array{
          One<Float>(), static_cast<Float>(0.2), One<Float>(), Zero<Float>(), Zero<Float>(), static_cast<Float>(0.3),
          static_cast<Float>(8), Two<Float>()
      };
      alignas(YMM_ALIGNMENT) Float weights[8];
      store(powerHeuristic(16, Float8(pdfs.data()), 4, Float8(otherPdfs.data())), weights);
      for (auto lane = 0; lane < 8; ++lane) {
        Assert::AreEqual(
            powerHeuristic(16, pdfs[lane], 4, otherPdfs[lane]), weights[lane], static_cast<Float>(1e-6), L"weight",
            LINE_INFO()
        );
      }
    }
  };
}
