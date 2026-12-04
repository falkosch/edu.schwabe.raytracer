#include "raytracing_tests.h"

#include <raytracing/common/noise/PerlinNoiseGenerator.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(PerlinNoiseGeneratorTest) {
  public:
    TEST_METHOD(isZeroAtTheLatticePoints) {
      // gradient noise vanishes at the corners of its cells, also at negative ones and in every dimension count
      const PerlinNoiseGenerator generator{7u};
      for (const auto &point :
           {Float4{One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(4)},
            Float4{static_cast<Float>(-3), Zero<Float>(), static_cast<Float>(-7), NegativeTwo<Float>()}}) {
        Assert::AreEqual(Zero<Float>(), generator.noise(x(point)), static_cast<Float>(1e-6), L"1D", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), generator.noise2(point), static_cast<Float>(1e-6), L"2D", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), generator.noise3(point), static_cast<Float>(1e-6), L"3D", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), generator.noise4(point), static_cast<Float>(1e-6), L"4D", LINE_INFO());
      }
    }

    TEST_METHOD(negativeCoordinatesDontRepeatTheCellAboveZero) {
      const PerlinNoiseGenerator generator{7u};
      auto differs = false;
      for (int i = 1; i < 10; ++i) {
        const auto t = static_cast<Float>(0.1) * static_cast<Float>(i);
        differs |=
            generator.noise3(Float4{t - One<Float>(), static_cast<Float>(0.4), static_cast<Float>(0.6), One<Float>()})
            != generator.noise3(Float4{t, static_cast<Float>(0.4), static_cast<Float>(0.6), One<Float>()});
      }
      Assert::IsTrue(differs, L"the cell [-1, 0] has its own gradients", LINE_INFO());
    }

    TEST_METHOD(isContinuousAcrossZero) {
      const PerlinNoiseGenerator generator{7u};
      const auto below = generator.noise3(
          Float4{static_cast<Float>(-1e-4), static_cast<Float>(0.4), static_cast<Float>(0.6), One<Float>()}
      );
      const auto above = generator.noise3(
          Float4{static_cast<Float>(1e-4), static_cast<Float>(0.4), static_cast<Float>(0.6), One<Float>()}
      );
      Assert::AreEqual(below, above, static_cast<Float>(1e-3), L"no jump at zero", LINE_INFO());
    }

    TEST_METHOD(noise4VariesAlongW) {
      const PerlinNoiseGenerator generator{7u};
      const Float4 point{static_cast<Float>(0.3), static_cast<Float>(0.6), static_cast<Float>(0.2), Zero<Float>()};
      auto previous = generator.noise4(point);
      auto differs = false;
      for (int i = 1; i <= 100; ++i) {
        const auto value = generator.noise4(replaceW(point, static_cast<Float>(0.01) * static_cast<Float>(i)));
        Assert::IsTrue(std::abs(value - previous) < static_cast<Float>(0.05), L"continuous along w", LINE_INFO());
        differs |= std::abs(value - generator.noise4(point)) > static_cast<Float>(0.01);
        previous = value;
      }
      Assert::IsTrue(differs, L"w is a noise dimension", LINE_INFO());
    }

    TEST_METHOD(valuesHaveZeroMeanAndRealVariation) {
      const PerlinNoiseGenerator generator{7u};
      constexpr int count = 4096;
      auto sum = Zero<Float>(), sumOfSquares = Zero<Float>(), maxMagnitude = Zero<Float>();
      for (int i = 0; i < count; ++i) {
        const Float4 point{
            static_cast<Float>(0.37) * static_cast<Float>(i % 16) - static_cast<Float>(3),
            static_cast<Float>(0.41) * static_cast<Float>((i / 16) % 16) - static_cast<Float>(3),
            static_cast<Float>(0.43) * static_cast<Float>(i / 256) - static_cast<Float>(3), One<Float>()
        };
        const auto value = generator.noise3(point);
        sum += value;
        sumOfSquares += value * value;
        maxMagnitude = std::max(maxMagnitude, std::abs(value));
      }
      const auto mean = sum / count;
      const auto deviation = std::sqrt(sumOfSquares / count - mean * mean);
      Assert::IsTrue(std::abs(mean) < static_cast<Float>(0.03), L"mean near zero", LINE_INFO());
      Assert::IsTrue(deviation > static_cast<Float>(0.05), L"values vary", LINE_INFO());
      Assert::IsTrue(maxMagnitude <= One<Float>(), L"values in range", LINE_INFO());
    }

    TEST_METHOD(deviationDescribesTheValues) {
      // points of Roberts' R3 sequence in [-8, 8)^3
      const PerlinNoiseGenerator generator{7u};
      constexpr int count = 65536;
      auto sum = 0.0, sumOfSquares = 0.0;
      for (int i = 0; i < count; ++i) {
        const auto t = static_cast<double>(i);
        const Float4 point{static_cast<Float>(16.0 * std::fmod(t * 0.8191725134, 1.0) - 8.0),
                           static_cast<Float>(16.0 * std::fmod(t * 0.6710436067, 1.0) - 8.0),
                           static_cast<Float>(16.0 * std::fmod(t * 0.5497004779, 1.0) - 8.0), One<Float>()};
        const auto value = static_cast<double>(generator.noise3(point));
        sum += value;
        sumOfSquares += value * value;
      }
      const auto mean = sum / count;
      const auto measured = static_cast<Float>(std::sqrt(sumOfSquares / count - mean * mean));
      Assert::AreEqual(
          generator.deviation(), measured, static_cast<Float>(0.1) * generator.deviation(), L"within 10 %", LINE_INFO()
      );
    }
  };
}
