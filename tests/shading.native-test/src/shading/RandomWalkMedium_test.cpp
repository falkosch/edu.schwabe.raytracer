#include "shading_tests.h"

#include <array>

namespace shading::test {
  TEST_CLASS(RandomWalkMediumTest) {
    // The mean throughput per wavelength of walks that leave a half space (below the plane z = 0) of the medium, having
    // entered it at the origin with Lambert's distribution: what the flat surface of a thick object reflects of even
    // light
    static void halfSpaceReflectance(const RandomWalkMedium &medium, const ASizeT walks, double reflected[Float8::SIZE]) {
      const auto up = OneZ<Float4>();
      const auto entries = LambertLobe(-up);
      const auto similar = medium.reduced();
      for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
        reflected[lane] = 0.0;
      }
      Float3 directions[Float3x8::SIZE_SOA];
      for (ASizeT walk = 0; walk < walks; ++walk) {
        const auto lane = walk % Float8::SIZE;
        if (lane == 0) {
          Float8 xiX, xiY;
          sequencePoints2D(sequenceOffset2D(17u), walk, xiX, xiY);
          store(entries.sample(xiX, xiY).directions, directions);
        }
        const auto seed = deriveSeed(23u, static_cast<UInt_32>(walk));
        auto direction = convert<Float4>(directions[lane]);
        auto depth = Zero<Float>();
        auto throughput = medium.entryThroughput;
        for (ASizeT bounce = 0; bounce < RandomWalkMedium::MaxBounces; ++bounce) {
          const auto &at = bounce > RandomWalkMedium::SimilarityBounces ? similar : medium;
          // every step its own random numbers: a walk has as many dimensions as steps
          const auto xi = sequencePoint2D(deriveSeed(seed, static_cast<UInt_32>(bounce * 2)), 0);
          Float8 picks;
          const auto distance = at.sampleDistance(throughput, x(xi), y(xi), picks);
          // the way to the plane along the direction
          const auto rise = z(direction);
          const auto toPlane = rise > Zero<Float>() ? depth / rise : std::numeric_limits<Float>::infinity();
          if (toPlane <= distance) {
            throughput = throughput * at.boundaryWeight(toPlane, picks);
            alignas(YMM_ALIGNMENT) Float lanes[Float8::SIZE];
            store(throughput, lanes);
            for (ASizeT i = 0; i < Float8::SIZE; ++i) {
              reflected[i] += static_cast<double>(lanes[i]);
            }
            break;
          }
          if (!(distance < std::numeric_limits<Float>::infinity())) {
            break;
          }
          throughput = throughput * at.scatteringWeight(distance, picks);
          depth -= rise * distance;
          direction = HenyeyGreensteinLobe(direction, at.anisotropy)
                          .sample(sequencePoint2D(deriveSeed(seed, static_cast<UInt_32>(bounce * 2 + 1)), 0));
        }
      }
      for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
        reflected[lane] /= static_cast<double>(walks);
      }
    }

  public:
    TEST_METHOD(aThickFlatMediumReflectsItsAlbedo) {
      // every wavelength its own albedo and mean free path: they share the walks. The brightest loses the most to the
      // walks given up after MaxBounces (0.95 reflects 0.91).
      alignas(YMM_ALIGNMENT) const Float albedos[Float8::SIZE] = {
          static_cast<Float>(0.1), static_cast<Float>(0.25), static_cast<Float>(0.4), static_cast<Float>(0.55),
          static_cast<Float>(0.7), static_cast<Float>(0.8), static_cast<Float>(0.85), static_cast<Float>(0.9)};
      alignas(YMM_ALIGNMENT) const Float paths[Float8::SIZE] = {
          static_cast<Float>(0.5), One<Float>(), Two<Float>(), One<Float>(), static_cast<Float>(0.5), One<Float>(),
          Two<Float>(), One<Float>()};
      for (const auto g : std::array{Zero<Float>(), static_cast<Float>(0.6), static_cast<Float>(-0.3)}) {
        const auto medium = RandomWalkMedium(Float8(albedos), Float8(paths), g);
        double reflected[Float8::SIZE];
        halfSpaceReflectance(medium, 40000, reflected);
        for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
          Assert::AreEqual(
              static_cast<double>(albedos[lane]), reflected[lane], 0.04, L"the albedo of all orders of scattering",
              LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(extinctionIsTheReciprocalMeanFreePath) {
      const auto medium = RandomWalkMedium(Float8(Half<Float>()), Float8(static_cast<Float>(0.25)), Zero<Float>());
      alignas(YMM_ALIGNMENT) Float sigmaT[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float sigmaS[Float8::SIZE];
      store(medium.sigmaT, sigmaT);
      store(medium.sigmaS, sigmaS);
      Assert::AreEqual(static_cast<Float>(4), sigmaT[0], static_cast<Float>(1e-5), L"sigma_t", LINE_INFO());
      Assert::IsTrue(sigmaS[0] > Zero<Float>() && sigmaS[0] < sigmaT[0], L"some of it scatters", LINE_INFO());
      Assert::IsTrue(medium.scatters(), L"scatters", LINE_INFO());
    }

    // the ends of the anisotropy's range, also for a black and a white medium: numbers, no more scattering than
    // extinction (the similar medium of g = -1 has twice the scattering)
    TEST_METHOD(fullAnisotropyGivesAMediumToo) {
      for (const auto g : std::array{NegativeOne<Float>(), One<Float>()}) {
        for (const auto albedo : std::array{Zero<Float>(), Half<Float>(), One<Float>()}) {
          const auto medium = RandomWalkMedium(Float8(albedo), Float8(static_cast<Float>(0.25)), g);
          for (const auto &at : {medium, medium.reduced()}) {
            alignas(YMM_ALIGNMENT) Float sigmaT[Float8::SIZE];
            alignas(YMM_ALIGNMENT) Float sigmaS[Float8::SIZE];
            alignas(YMM_ALIGNMENT) Float entry[Float8::SIZE];
            store(at.sigmaT, sigmaT);
            store(at.sigmaS, sigmaS);
            store(at.entryThroughput, entry);
            Assert::IsTrue(sigmaS[0] >= Zero<Float>() && sigmaS[0] <= sigmaT[0], L"sigma_s", LINE_INFO());
            Assert::IsTrue(sigmaT[0] >= Zero<Float>() && sigmaT[0] <= static_cast<Float>(8.001), L"sigma_t", LINE_INFO());
            Assert::IsTrue(entry[0] >= Zero<Float>() && entry[0] <= One<Float>(), L"entry", LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(noMeanFreePathScattersNothing) {
      const auto medium = RandomWalkMedium(Float8(Half<Float>()), Zero<Float8>(), Zero<Float>());
      Assert::IsFalse(medium.scatters(), L"scatters", LINE_INFO());
      Float8 picks;
      const auto distance = medium.sampleDistance(One<Float8>(), Half<Float>(), Half<Float>(), picks);
      Assert::IsFalse(distance < std::numeric_limits<Float>::infinity(), L"no scattering ahead", LINE_INFO());
    }

    TEST_METHOD(distancesFollowTheExtinction) {
      // one wavelength: the mean distance is the mean free path
      const auto path = static_cast<Float>(0.3);
      const auto medium = RandomWalkMedium(Float8(static_cast<Float>(0.8)), Float8(path), Zero<Float>());
      auto sum = 0.0;
      constexpr ASizeT Samples = 20000;
      for (ASizeT sample = 0; sample < Samples; ++sample) {
        const auto xi = sequencePoint2D(31u, sample);
        Float8 picks;
        sum += static_cast<double>(medium.sampleDistance(One<Float8>(), x(xi), y(xi), picks));
      }
      Assert::AreEqual(
          static_cast<double>(path), sum / static_cast<double>(Samples), 0.01, L"mean distance", LINE_INFO()
      );
    }

    TEST_METHOD(theReducedMediumKeepsTheAbsorption) {
      const auto medium = RandomWalkMedium(Float8(static_cast<Float>(0.7)), Float8(Half<Float>()), static_cast<Float>(0.6));
      const auto reduced = medium.reduced();
      alignas(YMM_ALIGNMENT) Float absorption[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float reducedAbsorption[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float scattering[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float reducedScattering[Float8::SIZE];
      store(medium.sigmaT - medium.sigmaS, absorption);
      store(reduced.sigmaT - reduced.sigmaS, reducedAbsorption);
      store(medium.sigmaS, scattering);
      store(reduced.sigmaS, reducedScattering);
      Assert::AreEqual(absorption[0], reducedAbsorption[0], static_cast<Float>(1e-5), L"absorption", LINE_INFO());
      Assert::AreEqual(
          scattering[0] * static_cast<Float>(0.4), reducedScattering[0], static_cast<Float>(1e-5), L"sigma_s (1 - g)",
          LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), reduced.anisotropy, L"isotropic", LINE_INFO());
    }
  };
}
