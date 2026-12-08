#include "shading_tests.h"

#include <array>

namespace shading::test {
  TEST_CLASS(RandomWalkMediumTest) {
    // The mean throughput per wavelength of walks that leave a slab of the medium (between the planes z = 0 and
    // z = -thickness; infinite: a half space) through the plane z = 0 (reflected) or the other one (transmitted),
    // having entered it at the origin with Lambert's distribution: what the flat surface of an object reflects and
    // lets through of even light. farShare of the walks are guided into the depth, the others back to the surface
    // (none guided with a negative share). seed: another set of walks.
    static void slabThroughput(
        const RandomWalkMedium &medium, const Float thickness, const Float farShare, const ASizeT walks,
        double reflected[Float8::SIZE], double transmitted[Float8::SIZE], const UInt_32 seed = 0
    ) {
      const auto up = OneZ<Float4>();
      const auto entries = LambertLobe(-up);
      const auto similar = medium.reduced();
      const auto guide = DwivediGuide(similar);
      for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
        reflected[lane] = 0.0;
        transmitted[lane] = 0.0;
      }
      // every far-th walk is a far one
      const auto far = farShare > Zero<Float>() ? static_cast<ASizeT>(One<Float>() / farShare + Half<Float>()) : 0;
      Float3 directions[Float3x8::SIZE_SOA];
      for (ASizeT walk = 0; walk < walks; ++walk) {
        const auto lane = walk % Float8::SIZE;
        if (lane == 0) {
          Float8 xiX, xiY;
          sequencePoints2D(sequenceOffset2D(17u + seed), walk, xiX, xiY);
          store(entries.sample(xiX, xiY).directions, directions);
        }
        const auto kind = farShare < Zero<Float>() ? RandomWalk::Kind::Unguided
                          : far > 0 && walk % far == far - 1 ? RandomWalk::Kind::Far
                                                             : RandomWalk::Kind::Near;
        auto path = RandomWalk(
            medium, similar, guide, up, convert<Float4>(directions[lane]), kind,
            far > 0 ? One<Float>() / static_cast<Float>(far) : Zero<Float>(),
            deriveSeed(deriveSeed(23u, seed), static_cast<UInt_32>(walk))
        );
        auto depth = Zero<Float>();
        Float4 direction;
        Float distance;
        while (path.step(direction, distance)) {
          // the way to the plane ahead along the direction
          const auto rise = z(direction);
          const auto toPlane = rise > Zero<Float>() ? depth / rise
                               : rise < Zero<Float>() ? (depth - thickness) / rise
                                                      : std::numeric_limits<Float>::infinity();
          if (toPlane <= distance) {
            path.cross(toPlane);
            alignas(YMM_ALIGNMENT) Float lanes[Float8::SIZE];
            store(path.throughput(), lanes);
            for (ASizeT i = 0; i < Float8::SIZE; ++i) {
              (rise > Zero<Float>() ? reflected : transmitted)[i] += static_cast<double>(lanes[i]);
            }
            break;
          }
          path.scatter();
          depth -= rise * distance;
        }
      }
      for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
        reflected[lane] /= static_cast<double>(walks);
        transmitted[lane] /= static_cast<double>(walks);
      }
    }

    static void halfSpaceReflectance(const RandomWalkMedium &medium, const ASizeT walks, double reflected[Float8::SIZE]) {
      double transmitted[Float8::SIZE];
      slabThroughput(medium, std::numeric_limits<Float>::infinity(), Zero<Float>(), walks, reflected, transmitted);
    }

  public:
    TEST_METHOD(aThickFlatMediumReflectsItsAlbedo) {
      // every wavelength its own albedo and mean free path: they share the walks. The brightest loses the most to the
      // longest walks.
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
              static_cast<double>(albedos[lane]), reflected[lane], 0.015, L"the albedo of all orders of scattering",
              LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(aNearlyWhiteMediumReflectsItsAlbedoToo) {
      // its walks take thousands of bounces: the roulette keeps their light (a white one reflects 0.996)
      alignas(YMM_ALIGNMENT) const Float albedos[Float8::SIZE] = {
          static_cast<Float>(0.9), static_cast<Float>(0.95), static_cast<Float>(0.98), static_cast<Float>(0.99),
          static_cast<Float>(0.995), One<Float>(), static_cast<Float>(0.97), static_cast<Float>(0.92)};
      const auto medium = RandomWalkMedium(Float8(albedos), One<Float8>(), Zero<Float>());
      double reflected[Float8::SIZE];
      halfSpaceReflectance(medium, 40000, reflected);
      for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
        Assert::AreEqual(static_cast<double>(albedos[lane]), reflected[lane], 0.006, L"the albedo", LINE_INFO());
      }
    }

    TEST_METHOD(guidedWalksReflectAndTransmitAsUnguidedOnes) {
      // near and far walks weigh each other: together they carry what unguided walks do, through the slab and back
      alignas(YMM_ALIGNMENT) const Float albedos[Float8::SIZE] = {
          static_cast<Float>(0.2), static_cast<Float>(0.5), static_cast<Float>(0.8), static_cast<Float>(0.9),
          static_cast<Float>(0.95), static_cast<Float>(0.6), static_cast<Float>(0.3), static_cast<Float>(0.7)};
      for (const auto g : std::array{Zero<Float>(), static_cast<Float>(0.6)}) {
        const auto medium = RandomWalkMedium(Float8(albedos), One<Float8>(), g);
        const auto thickness = Two<Float>();
        double reflected[Float8::SIZE];
        double transmitted[Float8::SIZE];
        slabThroughput(medium, thickness, NegativeOne<Float>(), 400000, reflected, transmitted);
        for (const auto farShare : std::array{Zero<Float>(), static_cast<Float>(0.25), Half<Float>()}) {
          double guidedReflected[Float8::SIZE];
          double guidedTransmitted[Float8::SIZE];
          slabThroughput(medium, thickness, farShare, 400000, guidedReflected, guidedTransmitted);
          for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
            Assert::AreEqual(reflected[lane], guidedReflected[lane], 0.015 * reflected[lane], L"reflected", LINE_INFO());
            Assert::AreEqual(
                transmitted[lane], guidedTransmitted[lane], 0.015 * transmitted[lane], L"transmitted", LINE_INFO()
            );
          }
        }
      }
    }

    TEST_METHOD(farWalksSpreadTheLightThroughAThickSlabLess) {
      // 10 mean free paths of a medium that reflects half: under 1 % passes. Of 16 walks, 4 guided to the far side
      // bring it with less than half the variance of 16 unguided ones.
      const auto medium = RandomWalkMedium(Float8(static_cast<Float>(0.52)), Float8(static_cast<Float>(0.09)), Zero<Float>());
      const auto thickness = static_cast<Float>(0.9);
      const auto spread = [&](const Float farShare, double &mean) {
        constexpr ASizeT Batches = 8000;
        constexpr ASizeT BatchWalks = 16;
        // the batches' walks one after the other: every far-th walk a far one
        double sum = 0.0, squares = 0.0;
        for (ASizeT batch = 0; batch < Batches; ++batch) {
          double reflected[Float8::SIZE];
          double transmitted[Float8::SIZE];
          slabThroughput(medium, thickness, farShare, BatchWalks, reflected, transmitted, static_cast<UInt_32>(batch));
          sum += transmitted[0];
          squares += transmitted[0] * transmitted[0];
        }
        mean = sum / Batches;
        return squares / Batches - mean * mean;
      };
      double unguidedMean, guidedMean;
      const auto unguided = spread(NegativeOne<Float>(), unguidedMean);
      const auto guided = spread(static_cast<Float>(0.25), guidedMean);
      Assert::IsTrue(unguidedMean > 0.004 && unguidedMean < 0.01, L"under 1 % passes", LINE_INFO());
      Assert::AreEqual(unguidedMean, guidedMean, 0.05 * unguidedMean, L"the same light", LINE_INFO());
      Assert::IsTrue(guided < 0.5 * unguided, L"less variance", LINE_INFO());
    }

    TEST_METHOD(anIsotropicMediumIsItsOwnReducedOne) {
      const auto medium = RandomWalkMedium(Float8(static_cast<Float>(0.7)), Float8(Half<Float>()), Zero<Float>());
      const auto reduced = medium.reduced();
      Assert::IsTrue(allTrue(medium.sigmaT == reduced.sigmaT), L"sigma_t", LINE_INFO());
      Assert::IsTrue(allTrue(medium.sigmaS == reduced.sigmaS), L"sigma_s", LINE_INFO());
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

    TEST_METHOD(aStepsWavelengthIsPickedByTheThroughputTimesItsAlpha) {
      // three wavelengths scatter (the others have no mean free path): their shares of the picks are their
      // single-scattering albedos, sigma_s / sigma_t, per their sum; the lane picked is the one the running sum of
      // the shares reaches the number in
      const auto path = Half<Float>();
      const auto none = Zero<Float>();
      const auto medium = RandomWalkMedium(
          Float8(Half<Float>(), static_cast<Float>(0.3), Half<Float>(), static_cast<Float>(0.9), Half<Float>(),
                 Half<Float>(), static_cast<Float>(0.3), Half<Float>()),
          Float8(none, path, none, path, none, none, path, none), Zero<Float>()
      );
      constexpr ASizeT First = 1;
      constexpr ASizeT Second = 3;
      constexpr ASizeT Third = 6;
      const auto alpha = [&medium](const ASizeT lane) { return medium.sigmaS[lane] / medium.sigmaT[lane]; };
      const auto sum = alpha(First) + alpha(Second) + alpha(Third);
      const auto tolerance = static_cast<Float>(1e-6);
      Float8 picks;
      Assert::AreEqual(
          First, medium.pickLane(One<Float8>(), Half<Float>() * alpha(First) / sum, picks), L"the first", LINE_INFO()
      );
      Assert::IsTrue(alpha(Second) > alpha(First), L"a brighter wavelength scatters more", LINE_INFO());
      for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
        const auto expected = lane == First || lane == Second || lane == Third ? alpha(lane) / sum : Zero<Float>();
        Assert::AreEqual(expected, picks[lane], tolerance, L"its share", LINE_INFO());
      }
      Assert::AreEqual(
          Second, medium.pickLane(One<Float8>(), (alpha(First) + Half<Float>() * alpha(Second)) / sum, picks),
          L"the second", LINE_INFO()
      );
      Assert::AreEqual(
          Third, medium.pickLane(One<Float8>(), One<Float>() - Half<Float>() * alpha(Third) / sum, picks),
          L"the third", LINE_INFO()
      );
      // a number at the sum's end, where rounding may leave the sum below it: the last lane with a share
      Assert::AreEqual(
          Third, medium.pickLane(One<Float8>(), std::nextafter(One<Float>(), Zero<Float>()), picks), L"the last",
          LINE_INFO()
      );
      // a wavelength without throughput isn't picked: the other two, alike, share the picks
      auto throughput = One<Float8>();
      throughput[Second] = Zero<Float>();
      Assert::AreEqual(Third, medium.pickLane(throughput, static_cast<Float>(0.6), picks), L"without it", LINE_INFO());
      Assert::AreEqual(Half<Float>(), picks[First], tolerance, L"half the picks", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), picks[Second], L"none", LINE_INFO());
      Assert::AreEqual(Half<Float>(), picks[Third], tolerance, L"the other half", LINE_INFO());
      // nothing left to pick
      Assert::AreEqual(
          Float8::SIZE, medium.pickLane(Zero<Float8>(), Half<Float>(), picks), L"no throughput", LINE_INFO()
      );
      Assert::IsTrue(allTrue(picks == Zero<Float8>()), L"no shares", LINE_INFO());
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
