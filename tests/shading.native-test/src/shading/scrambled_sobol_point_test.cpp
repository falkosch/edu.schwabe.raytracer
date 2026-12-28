#include "shading_tests.h"

#include <array>
#include <cmath>
#include <vector>

namespace shading::test {
  TEST_CLASS(ScrambledSobolPointTest) {
  public:
    TEST_METHOD(everyDimensionIsStratifiedAtEverySize) {
      for (const auto seed : {0u, 1u, 0xdeadbeefu}) {
        for (const ASizeT count : {ASizeT{8}, ASizeT{64}, ASizeT{1024}}) {
          // from any multiple of the number of points on
          for (const auto first : {ASizeT{0}, count, 5 * count}) {
            std::array<std::vector<int>, 8> strata;
            strata.fill(std::vector<int>(count));
            for (ASizeT i = 0; i < count; ++i) {
              const auto point = scrambledSobolPoint(seed, first + i);
              for (ASizeT dimension = 0; dimension < 8; ++dimension) {
                Assert::IsTrue(point[dimension] >= Zero<Float>() && point[dimension] < One<Float>(), L"in [0, 1)",
                               LINE_INFO());
                ++strata[dimension][static_cast<ASizeT>(point[dimension] * static_cast<Float>(count))];
              }
            }
            for (const auto &dimension : strata) {
              for (const auto points : dimension) {
                Assert::AreEqual(1, points, L"one point per stratum", LINE_INFO());
              }
            }
          }
        }
      }
    }

    TEST_METHOD(theFirstTwoDimensionsFillEveryElementaryRectangle) {
      // 256 points: one in each rectangle of the area 1 / 256, whatever its sides
      for (const auto seed : {3u, 77u}) {
        for (ASizeT columns = 1; columns <= 256; columns *= 2) {
          const auto rows = 256 / columns;
          std::vector<int> cells(256);
          for (ASizeT i = 0; i < 256; ++i) {
            const auto point = scrambledSobolPoint(seed, i);
            const auto column = static_cast<ASizeT>(point[0] * static_cast<Float>(columns));
            const auto row = static_cast<ASizeT>(point[1] * static_cast<Float>(rows));
            ++cells[row * columns + column];
          }
          for (const auto points : cells) {
            Assert::AreEqual(1, points, L"one point per rectangle", LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(theDimensionsAreIndependent) {
      // the covariance of independent uniform values: 0, that of a value with itself 1 / 12
      constexpr ASizeT Count = 4096;
      const auto covariance = [](const auto &a, const auto &b) {
        auto sum = 0.0;
        for (ASizeT i = 0; i < Count; ++i) {
          sum += (static_cast<double>(a(i)) - 0.5) * (static_cast<double>(b(i)) - 0.5);
        }
        return std::abs(sum / static_cast<double>(Count));
      };
      for (ASizeT i = 0; i < 8; ++i) {
        const auto a = [i](const ASizeT index) { return scrambledSobolPoint(5u, index)[i]; };
        Assert::IsTrue(covariance(a, a) > 0.08, L"spread", LINE_INFO());
        for (ASizeT j = 0; j < i; ++j) {
          const auto b = [j](const ASizeT index) { return scrambledSobolPoint(5u, index)[j]; };
          Assert::IsTrue(covariance(a, b) < 0.003, L"two dimensions", LINE_INFO());
        }
      }
    }

    TEST_METHOD(anotherSeedGivesOtherPoints) {
      // (of the same index in the same or in opposite halves of each dimension: the scrambling swaps the halves whole)
      for (ASizeT i = 0; i < 8; ++i) {
        auto apart = 0.0;
        for (ASizeT index = 0; index < 256; ++index) {
          apart += std::abs(static_cast<double>(scrambledSobolPoint(5u, index)[i] - scrambledSobolPoint(6u, index)[i]));
        }
        Assert::IsTrue(apart / 256.0 > 0.01, L"apart", LINE_INFO());
      }
    }
  };
}
