#include "raytracing_tests.h"

#include <raytracing/SubSampleSpread.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(SubSampleSpreadTest) {
  public:
    TEST_METHOD(equalSubSamplesHaveNoError) {
      auto spread = SubSampleSpread();
      for (auto i = 0; i < 9; ++i) {
        spread.add(Float4(static_cast<Float>(0.3), static_cast<Float>(0.2), static_cast<Float>(0.1), Zero<Float>()));
      }
      Assert::AreEqual(Zero<Float>(), spread.error(), static_cast<Float>(1e-6), L"no spread", LINE_INFO());
    }

    TEST_METHOD(errorIsTheStandardErrorOfTheMean) {
      // display values a and b, alternating over 8 sub-samples: the sample variance (a - b)^2 / 4 * 8 / 7, over 8
      const auto dark = zeroW(Float4(static_cast<Float>(0.05)));
      const auto bright = zeroW(Two<Float4>());
      auto spread = SubSampleSpread();
      for (auto i = 0; i < 8; ++i) {
        spread.add(i % 2 == 0 ? dark : bright);
      }
      const auto a = static_cast<double>(SubSampleSpread::displayValue(dark));
      const auto b = static_cast<double>(SubSampleSpread::displayValue(bright));
      const auto expected = std::sqrt((a - b) * (a - b) / 4.0 * 8.0 / 7.0 / 8.0);
      Assert::AreEqual(expected, static_cast<double>(spread.error()), 1e-5, L"standard error", LINE_INFO());
    }

    TEST_METHOD(oneSubSampleHasNoError) {
      auto spread = SubSampleSpread();
      spread.add(OneX<Float4>());
      Assert::AreEqual(Zero<Float>(), spread.error(), L"nothing to judge", LINE_INFO());
    }

    TEST_METHOD(displayValuesCompressTheHighlights) {
      // 0 stays 0, luminance 1 is (1/2)^(1/2.2), and no value reaches 1
      Assert::AreEqual(Zero<Float>(), SubSampleSpread::displayValue(Zero<Float4>()), L"black", LINE_INFO());
      Assert::AreEqual(
          std::pow(Half<Float>(), One<Float>() / static_cast<Float>(2.2)),
          SubSampleSpread::displayValue(zeroW(One<Float4>())), static_cast<Float>(1e-4), L"white of luminance 1",
          LINE_INFO()
      );
      Assert::IsTrue(
          SubSampleSpread::displayValue(zeroW(Float4(static_cast<Float>(1e6))))
              < One<Float>() + static_cast<Float>(1e-6),
          L"bounded", LINE_INFO()
      );
      Assert::IsTrue(SubSampleSpread::displayValue(OneY<Float4>())
                         > SubSampleSpread::displayValue(OneZ<Float4>()),
                     L"green is brighter than blue", LINE_INFO());
    }
  };
}
