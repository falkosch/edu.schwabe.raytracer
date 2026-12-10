#include "raytracing_tests.h"

#include <raytracing/SubSampleSpread.h>

#include <array>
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

    // A line-lit pixel: its 9 sub-samples 0 but one, which carries the line at 9 times the pixel's luminance. Paired
    // with a pixel lit alike, it has no error, where the spread of its own sub-samples is the mean itself; paired with
    // one whose line sub-sample differs, the error is that difference's share of the mean
    TEST_METHOD(pairedSubSamplesLeaveTheStrataOut) {
      const auto line = static_cast<Float>(4.5);
      std::array<Float8, 2> pixel{};
      std::array<Float8, 2> partner{};
      pixel[0][1] = line;
      partner[0][1] = line;
      Assert::AreEqual(
          Zero<Float>(), SubSampleSpread::pairedError(pixel.data(), partner.data(), 2, 9), L"alike", LINE_INFO()
      );

      auto own = SubSampleSpread();
      for (auto s = 0; s < 9; ++s) {
        own.add(zeroW(Float4(s == 1 ? line : Zero<Float>())));
      }
      Assert::IsTrue(own.error() > static_cast<Float>(0.1), L"the own spread counts the strata", LINE_INFO());

      // the partner's line 10 % dimmer: the mean's standard error is 0.45 / sqrt(2) / 9 in luminance
      partner[0][1] = line * static_cast<Float>(0.9);
      const auto mean = static_cast<double>(line) / 9.0;
      const auto linear = 0.45 / std::sqrt(2.0) / 9.0;
      const auto display = [](const double y) { return std::pow(y / (1.0 + y), 1.0 / 2.2); };
      Assert::AreEqual(
          (display(mean + linear) - display(mean - linear)) / 2.0,
          static_cast<double>(SubSampleSpread::pairedError(pixel.data(), partner.data(), 2, 9)), 1e-5,
          L"the difference's share", LINE_INFO()
      );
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
