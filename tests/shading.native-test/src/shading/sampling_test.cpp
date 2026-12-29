#include "shading_tests.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <vector>

namespace shading::test {
  TEST_CLASS(SamplingTest) {
  public:
    TEST_METHOD(deriveSeedIsDeterministicAndSpreads) {
      Assert::AreEqual(deriveSeed(7u, 3u), deriveSeed(7u, 3u), L"deterministic", LINE_INFO());
      std::set<UInt_32> seeds;
      for (UInt_32 pixel = 0; pixel < 64; ++pixel) {
        for (UInt_32 sample = 0; sample < 16; ++sample) {
          seeds.insert(deriveSeed(pixel, sample));
        }
      }
      Assert::AreEqual(size_t{64 * 16}, seeds.size(), L"neighbouring pixels and samples get their own seeds", LINE_INFO());
    }

    TEST_METHOD(sequencePointsStayInTheUnitSquareAndSpreadEvenly) {
      for (const auto seed : {0u, 1u, 0xdeadbeefu}) {
        std::array<int, 4> quadrants{};
        for (ASizeT i = 0; i < 16; ++i) {
          const auto point = sequencePoint2D(seed, i);
          Assert::IsTrue(x(point) >= Zero<Float>() && x(point) < One<Float>(), L"x in [0, 1)", LINE_INFO());
          Assert::IsTrue(y(point) >= Zero<Float>() && y(point) < One<Float>(), L"y in [0, 1)", LINE_INFO());
          ++quadrants[(x(point) < Half<Float>() ? 0 : 1) + (y(point) < Half<Float>() ? 0 : 2)];
        }
        for (const auto count : quadrants) {
          Assert::IsTrue(count >= 2 && count <= 6, L"16 points leave no quadrant empty or crowded", LINE_INFO());
        }
      }
    }

    TEST_METHOD(stratifiedIndicesSpreadTheSubSamplesJointly) {
      // the smallest distance on the torus between the points of 9 sub-samples with n samples each
      const auto closest = [](const UInt_32 seed, const ASizeT n, const ASizeT stride) {
        std::vector<Float4> points;
        for (UInt_32 stratum = 0; stratum < 9; ++stratum) {
          for (ASizeT sample = 0; sample < n; ++sample) {
            points.push_back(sequencePoint2D(seed, stratifiedIndex(stratum, stride, sample)));
          }
        }
        auto smallest = Two<Float>();
        for (ASizeT i = 0; i < points.size(); ++i) {
          for (ASizeT j = i + 1; j < points.size(); ++j) {
            const auto dx = std::abs(x(points[i]) - x(points[j]));
            const auto dy = std::abs(y(points[i]) - y(points[j]));
            smallest = std::min(smallest, std::hypot(std::min(dx, One<Float>() - dx), std::min(dy, One<Float>() - dy)));
          }
        }
        return smallest;
      };
      for (const auto seed : {0u, 1u, 7u, 0xdeadbeefu}) {
        // the blocks of 1 or 2 samples keep apart like one sequence
        Assert::IsTrue(closest(seed, 1, 1) > static_cast<Float>(0.2), L"1 sample per sub-sample", LINE_INFO());
        Assert::IsTrue(closest(seed, 2, 2) > static_cast<Float>(0.1), L"2 samples per sub-sample", LINE_INFO());
        // the most samples (16) as the stride lines the few samples up
        Assert::IsTrue(closest(seed, 1, 16) < static_cast<Float>(0.2), L"a fixed stride, 1 sample", LINE_INFO());
        Assert::IsTrue(closest(seed, 2, 16) < static_cast<Float>(0.1), L"a fixed stride, 2 samples", LINE_INFO());
      }
    }

    TEST_METHOD(deriveSeedsHashesEachLaneLikeDeriveSeed) {
      for (const auto seed : {0u, 1u, 0x12345678u, 0xffffffffu}) {
        for (const auto first : {0u, 1u, 9u, 0xfffffffcu}) {
          alignas(YMM_ALIGNMENT) UInt_32 lanes[8];
          store(deriveSeeds(seed, first), lanes);
          for (UInt_32 i = 0; i < 8; ++i) {
            Assert::AreEqual(deriveSeed(seed, first + i), lanes[i], L"lane i is deriveSeed(seed, first + i)",
                             LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(deriveSeedsHashesSeedsAndValuesPerLane) {
      const auto seeds = UInt8_32(0u, 1u, 2u, 0x12345678u, 0xffffffffu, 77u, 77u, 9u);
      const auto values = UInt8_32(0u, 1u, 0xffffffffu, 5u, 0u, 3u, 4u, 0x80000000u);
      const auto lanes = deriveSeeds(seeds, values);
      for (ASizeT lane = 0; lane < 8; ++lane) {
        Assert::AreEqual(deriveSeed(seeds[lane], values[lane]), lanes[lane], L"each lane", LINE_INFO());
      }
    }

    TEST_METHOD(deriveSeedKeepsItsValues) {
      // values of the scalar implementation before the SIMD lanes: the sample patterns of the images stay
      Assert::AreEqual(0xae6f80f1u, deriveSeed(0u, 0u), L"seed 0, value 0", LINE_INFO());
      Assert::AreEqual(0x7f58f66bu, deriveSeed(1u, 1u), L"seed 1, value 1", LINE_INFO());
      Assert::AreEqual(0xa8c4a106u, deriveSeed(0x12345678u, 9u), L"seed 0x12345678, value 9", LINE_INFO());
    }

    TEST_METHOD(sequenceOffsetIsTheScalarHashOfTheSeed) {
      // the upper 24 bits of lowbias32 of the seed (x) and of the seed ^ 0x5bd1e995 (y), from the scalar
      // implementation before the SIMD lanes
      struct Expected {
        UInt_32 seed;
        UInt_32 x;
        UInt_32 y;
      };
      for (const auto &e : {Expected{0u, 0u, 8072180u}, Expected{7u, 9735073u, 15274982u},
                            Expected{0xdeadbeefu, 15083718u, 12088960u}}) {
        const auto offset = sequenceOffset2D(e.seed);
        Assert::AreEqual(e.x, x(offset) >> 8u, L"x", LINE_INFO());
        Assert::AreEqual(e.y, y(offset) >> 8u, L"y", LINE_INFO());
        Assert::AreEqual(0u, z(offset), L"z is 0", LINE_INFO());
        Assert::AreEqual(0u, w(offset), L"w is 0", LINE_INFO());
        // the point at the index 0 is the shift as a float, as the offset was before the fixed point
        const auto first = sequencePoint2D(e.seed, 0);
        Assert::AreEqual(static_cast<Float>(e.x) / static_cast<Float>(16777216), x(first), L"x at 0", LINE_INFO());
        Assert::AreEqual(static_cast<Float>(e.y) / static_cast<Float>(16777216), y(first), L"y at 0", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), z(first), L"z at 0", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), w(first), L"w at 0", LINE_INFO());
        for (ASizeT i = 0; i < 32; ++i) {
          Assert::AreEqual(x(sequencePoint2D(e.seed, i)), x(sequencePoint2D(offset, i)), L"x", LINE_INFO());
          Assert::AreEqual(y(sequencePoint2D(e.seed, i)), y(sequencePoint2D(offset, i)), L"y", LINE_INFO());
        }
      }
    }

    TEST_METHOD(seedsShiftTheSequence) {
      Assert::AreNotEqual(x(sequencePoint2D(1u, 0)), x(sequencePoint2D(2u, 0)), L"own pattern per seed", LINE_INFO());
    }

    TEST_METHOD(ggxReflectionsWidenWithTheRoughness) {
      // seen from straight above, the reflected directions gather around the normal, the more the smoother; a
      // microfacet tilted by more than 45 degrees reflects below the surface, which counts as 0
      const Float4 N{OneY<Float4>()};
      const auto meanCosine = [&N](const Float alpha) {
        auto sum = Zero<Float>();
        for (ASizeT i = 0; i < 64; ++i) {
          const auto L = sampleGGX(N, N, sequencePoint2D(5u, i), alpha);
          Assert::AreEqual(One<Float>(), length3(L), static_cast<Float>(1e-4), L"a unit direction", LINE_INFO());
          sum += max(dot3(L, N), Zero<Float>());
        }
        return sum / static_cast<Float>(64);
      };
      const auto smooth = meanCosine(static_cast<Float>(0.05));
      const auto rough = meanCosine(Half<Float>());
      // the GGX tail leaves a mean cosine of about 0.975 for the alpha 0.05
      Assert::IsTrue(smooth > static_cast<Float>(0.95), L"a smooth surface reflects nearly straight back", LINE_INFO());
      Assert::IsTrue(rough < smooth - static_cast<Float>(0.2), L"a rough surface spreads the reflections", LINE_INFO());
    }

    TEST_METHOD(theSequenceOfOneVariableSpreadsEvenlyAndApartFromThePlanes) {
      // 1024 points in [0, 1): every 64th of the interval has its 16 within a few, whatever the seed and wherever
      // the blocks start; and it doesn't follow a 2D sequence's coordinates of the same indices
      for (const UInt_32 seed : {0u, 7u, 0x9e3779b9u}) {
        ASizeT bins[64]{};
        const auto offset = sequenceOffset2D(seed);
        auto withX = 0.0;
        auto withY = 0.0;
        for (ASizeT first = 0; first < 1024; first += 8) {
          const auto points = sequencePoints1D(seed, first);
          Float8 planeX, planeY;
          sequencePoints2D(offset, first, planeX, planeY);
          for (ASizeT lane = 0; lane < 8; ++lane) {
            const auto point = points[lane];
            Assert::IsTrue(point >= Zero<Float>() && point < One<Float>(), L"within [0, 1)", LINE_INFO());
            ++bins[static_cast<ASizeT>(point * static_cast<Float>(64))];
            withX += (static_cast<double>(point) - 0.5) * (static_cast<double>(planeX[lane]) - 0.5);
            withY += (static_cast<double>(point) - 0.5) * (static_cast<double>(planeY[lane]) - 0.5);
          }
        }
        for (const auto count : bins) {
          Assert::IsTrue(count >= 13 && count <= 19, L"16 per 64th, within 3", LINE_INFO());
        }
        // the correlation of independent uniform variables: their covariance per 1 / 12
        Assert::IsTrue(std::abs(withX / 1024 * 12) < 0.05, L"apart from the plane's x", LINE_INFO());
        Assert::IsTrue(std::abs(withY / 1024 * 12) < 0.05, L"apart from the plane's y", LINE_INFO());
      }
      // the lanes continue the sequence: a block from index 3 on is the points 3 to 10
      const auto shifted = sequencePoints1D(7u, 3);
      const auto first = sequencePoints1D(7u, 0);
      const auto second = sequencePoints1D(7u, 8);
      for (ASizeT lane = 0; lane < 8; ++lane) {
        const auto index = lane + 3;
        const auto expected = index < 8 ? first[index] : second[index - 8];
        Assert::AreEqual(expected, shifted[lane], static_cast<Float>(1e-6), L"the same points", LINE_INFO());
      }
    }

    TEST_METHOD(sequencePointsInLanesAreTheSequencesPoints) {
      // exactly, on every compiler (integer sums), also where the index wraps around at 2^32
      const auto offset = sequenceOffset2D(11u);
      for (const ASizeT first : {ASizeT{0}, ASizeT{5}, ASizeT{1000}, ASizeT{1} << 20, ASizeT{0xfffffffc}}) {
        Float8 xiX, xiY;
        sequencePoints2D(offset, first, xiX, xiY);
        alignas(YMM_ALIGNMENT) Float xs[8], ys[8];
        store(xiX, xs);
        store(xiY, ys);
        for (ASizeT lane = 0; lane < 8; ++lane) {
          const auto point = sequencePoint2D(offset, first + lane);
          Assert::AreEqual(x(point), xs[lane], L"x", LINE_INFO());
          Assert::AreEqual(y(point), ys[lane], L"y", LINE_INFO());
        }
      }
    }

    TEST_METHOD(sequencePointsKeepTheirStepAtLargeIndices) {
      // consecutive points lie R2 apart (on the torus) to the last of their 24 bits at any index; float sums kept 11
      // bits at the index 9000 and none at 2^24
      constexpr double R2X = 0.7548776662466927;
      constexpr double R2Y = 0.5698402909980532;
      const auto offset = sequenceOffset2D(3u);
      const auto torusStep = [](const Float a, const Float b) {
        const auto step = static_cast<double>(b) - static_cast<double>(a);
        return step < 0.0 ? step + 1.0 : step;
      };
      for (const ASizeT index : {ASizeT{9000}, ASizeT{1} << 20, ASizeT{1} << 24, ASizeT{0xfffffffe}}) {
        const auto point = sequencePoint2D(offset, index);
        const auto next = sequencePoint2D(offset, index + 1);
        Assert::AreEqual(R2X, torusStep(x(point), x(next)), 1e-7, L"x step", LINE_INFO());
        Assert::AreEqual(R2Y, torusStep(y(point), y(next)), 1e-7, L"y step", LINE_INFO());
      }
    }
  };
}
