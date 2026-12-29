#include "raytracing_tests.h"

#include <raytracing/common/noise/SimplexNoiseGenerator.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace raytracer::test {
  TEST_CLASS(SimplexNoiseGeneratorTest) {
    // The generator with the bit-pattern table of Ken Perlin's reference implementation ("Noise hardware", SIGGRAPH
    // 2002 course notes) instead of a seeded random one, so its values can be compared with the reference.
    class ReferenceSimplexNoiseGenerator final : public SimplexNoiseGenerator {
    public:
      ReferenceSimplexNoiseGenerator() : SimplexNoiseGenerator(0u) {
        static constexpr std::array<Int, N> T{0x15, 0x38, 0x32, 0x2c, 0x0d, 0x13, 0x07, 0x2a};
        std::ranges::copy(T, simplexGrid);
      }
    };

    static Float4 gridPoint(const int i) {
      // a lattice that isn't aligned with the simplex grid
      return Float4{
          static_cast<Float>(0.37) * static_cast<Float>(i % 16),
          static_cast<Float>(0.41) * static_cast<Float>((i / 16) % 16),
          static_cast<Float>(0.43) * static_cast<Float>(i / 256), One<Float>()
      };
    }

  public:
    TEST_METHOD(matchesReferenceImplementation) {
      // expected values computed with the reference implementation (double precision)
      const ReferenceSimplexNoiseGenerator generator{};
      const std::array<std::pair<Float4, Float>, 6> expected{{
          {Float4{static_cast<Float>(0.3), static_cast<Float>(0.7), static_cast<Float>(0.2), One<Float>()},
           static_cast<Float>(0.133673504)},
          {Float4{static_cast<Float>(1.25), -Half<Float>(), static_cast<Float>(2.75), One<Float>()},
           static_cast<Float>(-0.0115956308)},
          {Float4{static_cast<Float>(-3.1), static_cast<Float>(4.2), static_cast<Float>(-0.6), One<Float>()},
           static_cast<Float>(0.150845630)},
          {Float4{static_cast<Float>(10.5), static_cast<Float>(0.25), static_cast<Float>(-7.75), One<Float>()},
           static_cast<Float>(-0.101813281)},
          {oneW(Float4(static_cast<Float>(0.1))), static_cast<Float>(0.0857751120)},
          {Float4{static_cast<Float>(5.6), static_cast<Float>(-2.3), static_cast<Float>(8.9), One<Float>()},
           static_cast<Float>(0.0428661143)},
      }};
      for (const auto &[point, value] : expected) {
        Assert::AreEqual(value, generator.noise3(point), static_cast<Float>(1e-5), L"reference value", LINE_INFO());
      }
    }

    TEST_METHOD(ignoresTheWComponent) {
      const SimplexNoiseGenerator generator{7u};
      for (int i = 0; i < 64; ++i) {
        const auto point = gridPoint(i * 61);
        Assert::AreEqual(
            generator.noise3(replaceW(point, Zero<Float>())), generator.noise3(replaceW(point, static_cast<Float>(5))),
            static_cast<Float>(1e-6), L"w doesn't change the value", LINE_INFO()
        );
      }
    }

    TEST_METHOD(valuesHaveZeroMeanAndRealVariation) {
      const SimplexNoiseGenerator generator{7u};
      constexpr int count = 4096;
      auto sum = Zero<Float>(), sumOfSquares = Zero<Float>(), maxMagnitude = Zero<Float>();
      for (int i = 0; i < count; ++i) {
        const auto value = generator.noise3(gridPoint(i));
        sum += value;
        sumOfSquares += value * value;
        maxMagnitude = std::max(maxMagnitude, std::abs(value));
      }
      const auto mean = sum / count;
      const auto deviation = std::sqrt(sumOfSquares / count - mean * mean);
      Assert::IsTrue(std::abs(mean) < static_cast<Float>(0.02), L"mean near zero", LINE_INFO());
      Assert::IsTrue(deviation > static_cast<Float>(0.05), L"values vary", LINE_INFO());
      Assert::IsTrue(maxMagnitude < Half<Float>(), L"values in range", LINE_INFO());
    }

    TEST_METHOD(isContinuous) {
      const SimplexNoiseGenerator generator{7u};
      const Float4 direction{
          static_cast<Float>(0.31), static_cast<Float>(-0.52), static_cast<Float>(0.79), Zero<Float>()
      };
      const auto step = static_cast<Float>(1e-3);
      auto previous = generator.noise3(
          Float4{static_cast<Float>(0.2), static_cast<Float>(0.3), static_cast<Float>(0.4), One<Float>()}
      );
      for (int i = 1; i < 4000; ++i) {
        const auto value = generator.noise3(
            Float4{static_cast<Float>(0.2), static_cast<Float>(0.3), static_cast<Float>(0.4), One<Float>()}
            + direction * (step * static_cast<Float>(i))
        );
        Assert::IsTrue(
            std::abs(value - previous) < static_cast<Float>(0.01), L"no jumps between neighbours", LINE_INFO()
        );
        previous = value;
      }
    }

    TEST_METHOD(staysInItsTablesWhereAPointIsNoNumber) {
      // (an index beyond the table read other memory)
      const SimplexNoiseGenerator generator{7u};
      const auto nan = NotANumber<Float>();
      const auto infinite = Infinity<Float>();
      const auto one = One<Float>();
      for (const auto& point : {Float4{nan, nan, nan, one}, Float4{nan, one, one, one}, Float4{one, nan, one, one},
                                Float4{one, one, nan, one}, Float4{infinite, one, -infinite, one}}) {
        const auto value = generator.noise3(point);
        Assert::IsTrue(!(std::abs(value) > static_cast<Float>(10)), L"no number or one of the noise's", LINE_INFO());
      }
    }

    TEST_METHOD(sameSeedSameValuesOtherSeedOtherValues) {
      const SimplexNoiseGenerator a{7u}, b{7u}, c{8u};
      auto differs = false;
      for (int i = 0; i < 256; ++i) {
        const auto point = gridPoint(i * 13);
        Assert::AreEqual(a.noise3(point), b.noise3(point), L"deterministic for a seed", LINE_INFO());
        differs |= a.noise3(point) != c.noise3(point);
      }
      Assert::IsTrue(differs, L"another seed gives other values", LINE_INFO());
    }

    TEST_METHOD(deviationDescribesTheValues) {
      // points of Roberts' R3 sequence in [-8, 8)^3
      const SimplexNoiseGenerator generator{7u};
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
