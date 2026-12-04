#include "raytracing_tests.h"

#include <raytracing/shading/sampling.h>
#include <raytracing/shading/brdf/sample_lambert.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(SampleLambertTest) {
    // The directions of an n x n grid of cell centers in the unit square around N; calls visit(direction) for each
    template <typename Visit>
    static void forGrid(const Float4 &N, const int n, Visit visit) {
      for (auto i = 0; i < n; ++i) {
        for (auto j = 0; j < n; ++j) {
          const auto xi = Float4(
              (static_cast<Float>(i) + Half<Float>()) / static_cast<Float>(n),
              (static_cast<Float>(j) + Half<Float>()) / static_cast<Float>(n), Zero<Float>(), Zero<Float>()
          );
          visit(brdf::sampleLambert(N, xi));
        }
      }
    }

  public:
    TEST_METHOD(directionsAreUnitVectorsAboveTheSurface) {
      for (const auto &N :
           {normalize3(Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>())), OneY<Float4>(),
            Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>())}) {
        forGrid(N, 32, [&](const Float4 &direction) {
          Assert::AreEqual(One<Float>(), length3(direction), static_cast<Float>(1e-5), L"unit length", LINE_INFO());
          Assert::IsTrue(dot3(N, direction) >= Zero<Float>(), L"in the hemisphere of N", LINE_INFO());
          Assert::AreEqual(Zero<Float>(), w(direction), L"a direction", LINE_INFO());
        });
      }
    }

    TEST_METHOD(centerOfTheSquareIsTheNormal) {
      const auto N = normalize3(Float4(NegativeOne<Float>(), Half<Float>(), Two<Float>(), Zero<Float>()));
      const auto direction = brdf::sampleLambert(N, Float4(Half<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>()));
      Assert::AreEqual(One<Float>(), dot3(N, direction), static_cast<Float>(1e-6), L"straight up", LINE_INFO());
    }

    TEST_METHOD(cosinesFollowLambertsDistribution) {
      // with the density cos / pi, the mean cosine is 2/3 and the mean squared cosine 1/2; a cone of the half angle
      // theta holds sin^2 theta of the directions (n: the grid's cells inside 45 degrees, 140 x 140 of 198 x 198, are
      // half of them, and none lies close to the edge)
      const auto N =
          normalize3(Float4(static_cast<Float>(0.3), static_cast<Float>(-0.4), Half<Float>(), Zero<Float>()));
      constexpr auto n = 198;
      auto cosineSum = 0.0;
      auto squaredSum = 0.0;
      auto withinCone = 0;
      forGrid(N, n, [&](const Float4 &direction) {
        const auto cosine = static_cast<double>(dot3(N, direction));
        cosineSum += cosine;
        squaredSum += cosine * cosine;
        withinCone += cosine > std::cos(3.14159265358979 / 4.0) ? 1 : 0;
      });
      const auto count = static_cast<double>(n * n);
      Assert::AreEqual(2.0 / 3.0, cosineSum / count, 2e-3, L"mean cosine", LINE_INFO());
      Assert::AreEqual(0.5, squaredSum / count, 1e-3, L"mean squared cosine", LINE_INFO());
      Assert::AreEqual(0.5, withinCone / count, 1e-3, L"half within 45 degrees", LINE_INFO());
    }

    TEST_METHOD(azimuthsSpreadEvenly) {
      // the tangent frame's quadrants get a quarter each
      const auto N = OneZ<Float4>();
      int quadrants[4]{};
      constexpr auto n = 64;
      forGrid(N, n, [&](const Float4 &direction) {
        const auto index = (x(direction) >= Zero<Float>() ? 0 : 1) + (y(direction) >= Zero<Float>() ? 0 : 2);
        ++quadrants[index];
      });
      for (const auto count : quadrants) {
        Assert::AreEqual(n * n / 4, count, L"a quarter per quadrant", LINE_INFO());
      }
    }

    TEST_METHOD(laneDirectionsMatchTheSingleOnes) {
      for (const auto &N :
           {normalize3(Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>())), OneY<Float4>(),
            Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>())}) {
        const auto offset = sequenceOffset2D(9u);
        for (ASizeT first = 0; first < 64; first += 8) {
          Float8 xiX, xiY;
          sequencePoints2D(offset, first, xiX, xiY);
          Float3 directionsLanes[Float3x8::SIZE_SOA];
          store(brdf::sampleLambert(N, xiX, xiY), directionsLanes);
          Float4 directions[Float3x8::SIZE_SOA];
          for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
            directions[lane] = convert<Float4>(directionsLanes[lane]);
          }
          for (ASizeT lane = 0; lane < 8; ++lane) {
            const auto expected = brdf::sampleLambert(N, sequencePoint2D(offset, first + lane));
            Assert::AreEqual(
                Zero<Float>(), length3(directions[lane] - expected), static_cast<Float>(1e-5), L"direction", LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), w(directions[lane]), L"a direction", LINE_INFO());
          }
        }
      }
    }
  };
}
