#include "raytracing_tests.h"

#include <raytracing/IrradianceCache.h>
#include <raytracing/scene/Scene.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vector>

namespace raytracer::test {
  TEST_CLASS(IrradianceCacheTest) {
    static constexpr auto Accuracy = static_cast<Float>(0.2);

    // Two spectral contexts for the cache's records
    struct Contexts {
      Scene scene{};
      std::vector<SpectralContext, AlignedAllocator<SpectralContext>> contexts;

      Contexts() {
        contexts.push_back(
            scene.createSpectralContext(spectral::LAMBDA_MIN + static_cast<Float>(0.25) * spectral::LAMBDA_RANGE)
        );
        contexts.push_back(
            scene.createSpectralContext(spectral::LAMBDA_MIN + static_cast<Float>(0.75) * spectral::LAMBDA_RANGE)
        );
      }
    };

    // A record on the floor (normal +y) at the point, of radius 1 and the irradiance in every wavelength
    static IrradianceRecord floorRecord(const Float4 &position, const Float irradiance) {
      auto record = IrradianceRecord();
      record.position = position;
      record.normal = OneY<Float4>();
      record.irradiance = spectral::Spectrum{spectral::SpectralVector(irradiance)};
      record.radius = One<Float>();
      return record;
    }

    static const Float4 &up() {
      static const auto normal = OneY<Float4>();
      return normal;
    }

    // The irradiance interpolated in context 0 (averaged over the wavelengths), -1 where no record is valid
    static Float irradianceAt(const IrradianceCache &cache, const Float4 &position, const Float4 &normal) {
      auto irradiance = spectral::Spectrum::zero();
      if (!(cache.interpolate(0, position, normal, irradiance) > Zero<Float>())) {
        return NegativeOne<Float>();
      }
      return horizontalSum(irradiance.data) / static_cast<Float>(8);
    }

    // A cache of the two contexts with the records in context 0, one level
    static IrradianceCache cacheOf(const Contexts &contexts, const std::vector<IrradianceRecord> &records) {
      auto cache = IrradianceCache(contexts.contexts.data(), 2, 1, Accuracy);
      cache.addLevel({records, {}});
      return cache;
    }

  public:
    TEST_METHOD(aRecordGivesItsIrradianceAtItsPoint) {
      const auto contexts = Contexts();
      const auto cache = cacheOf(contexts, {floorRecord(OneW<Float4>(), static_cast<Float>(3))});
      Assert::AreEqual(
          static_cast<Float>(3), irradianceAt(cache, OneW<Float4>(), up()), static_cast<Float>(1e-6), L"at", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(3),
          irradianceAt(
              cache, Float4(static_cast<Float>(0.1), Zero<Float>(), static_cast<Float>(0.05), One<Float>()), up()
          ),
          static_cast<Float>(1e-6), L"near", LINE_INFO()
      );
    }

    TEST_METHOD(aRecordIsValidWithinItsAccuracy) {
      const auto contexts = Contexts();
      const auto cache = cacheOf(contexts, {floorRecord(OneW<Float4>(), static_cast<Float>(3))});
      // |x - x_i| / R below a = 0.2 along the floor, not beyond
      Assert::AreEqual(
          static_cast<Float>(3),
          irradianceAt(cache, Float4(static_cast<Float>(0.19), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"in", LINE_INFO()
      );
      Assert::AreEqual(
          NegativeOne<Float>(),
          irradianceAt(cache, Float4(static_cast<Float>(0.21), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          L"out", LINE_INFO()
      );
      // 0.5 sqrt(1 - cos) below a: tilted by 30 degrees (0.183) valid, by 40 degrees (0.242) not, by 20 degrees
      // (0.123) with the distance (0.1) not
      const auto tilted = [](const Float degrees) {
        const auto angle = degrees * Pi<Float>() / static_cast<Float>(180);
        return Float4(std::sin(angle), std::cos(angle), Zero<Float>(), Zero<Float>());
      };
      Assert::AreEqual(
          static_cast<Float>(3), irradianceAt(cache, OneW<Float4>(), tilted(static_cast<Float>(30))),
          static_cast<Float>(1e-6), L"tilted", LINE_INFO()
      );
      Assert::AreEqual(NegativeOne<Float>(), irradianceAt(cache, OneW<Float4>(), tilted(static_cast<Float>(40))),
                       L"tilted too far", LINE_INFO());
      Assert::AreEqual(
          NegativeOne<Float>(),
          irradianceAt(
              cache, Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), One<Float>()),
              tilted(static_cast<Float>(20))
          ),
          L"tilted and off", LINE_INFO()
      );
    }

    TEST_METHOD(aRecordInFrontOfThePointDoesntApply) {
      // the point lies 0.1 below the record's floor: the record is in front of it
      const auto contexts = Contexts();
      const auto cache = cacheOf(contexts, {floorRecord(OneW<Float4>(), static_cast<Float>(3))});
      Assert::AreEqual(
          NegativeOne<Float>(),
          irradianceAt(cache, Float4(Zero<Float>(), static_cast<Float>(-0.1), Zero<Float>(), One<Float>()), up()),
          L"below", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(3),
          irradianceAt(cache, Float4(Zero<Float>(), static_cast<Float>(0.1), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"above", LINE_INFO()
      );
    }

    TEST_METHOD(theNearerRecordWeighsMore) {
      const auto contexts = Contexts();
      const auto cache = cacheOf(
          contexts,
          {floorRecord(OneW<Float4>(), One<Float>()),
           floorRecord(
               Float4(static_cast<Float>(0.2), Zero<Float>(), Zero<Float>(), One<Float>()), static_cast<Float>(3)
           )}
      );
      const auto middle =
          irradianceAt(cache, Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), One<Float>()), up());
      const auto nearFirst =
          irradianceAt(cache, Float4(static_cast<Float>(0.05), Zero<Float>(), Zero<Float>(), One<Float>()), up());
      Assert::AreEqual(Two<Float>(), middle, static_cast<Float>(1e-5), L"middle", LINE_INFO());
      Assert::IsTrue(nearFirst > One<Float>() && nearFirst < middle, L"nearer the first", LINE_INFO());
    }

    TEST_METHOD(eachContextHasItsOwnRecords) {
      const auto contexts = Contexts();
      const auto cache = cacheOf(contexts, {floorRecord(OneW<Float4>(), static_cast<Float>(3))});
      auto irradiance = spectral::Spectrum::zero();
      Assert::AreEqual(Zero<Float>(), cache.interpolate(1, OneW<Float4>(), up(), irradiance), L"context 1",
                       LINE_INFO());
      Assert::AreEqual(One<ASizeT>(), cache.contextIndex(&contexts.contexts[1]), L"index", LINE_INFO());
      const auto other = contexts.scene.createSpectralContext(spectral::LAMBDA_MIN);
      Assert::AreEqual(Two<ASizeT>(), cache.contextIndex(&other), L"no records", LINE_INFO());
      Assert::AreEqual(One<ASizeT>(), cache.size(), L"size", LINE_INFO());
    }

    TEST_METHOD(levelsAddUp) {
      // a later level's record next to an earlier level's: both found where both are valid
      const auto contexts = Contexts();
      auto cache = IrradianceCache(contexts.contexts.data(), 2, 1, Accuracy);
      cache.addLevel({{floorRecord(OneW<Float4>(), One<Float>())}, {}});
      cache.addLevel(
          {{floorRecord(
               Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), One<Float>()), static_cast<Float>(5)
           )},
           {}}
      );
      Assert::AreEqual(
          static_cast<Float>(3),
          irradianceAt(cache, Float4(static_cast<Float>(0.05), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-5), L"both", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(),
          irradianceAt(cache, Float4(static_cast<Float>(-0.15), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"the first only", LINE_INFO()
      );
    }

    TEST_METHOD(recordsOfALaterFrameMergeIntoTheGrids) {
      // a later frame's records beside an earlier frame's: one of the same size (it fits the grid there is), one a
      // hundredth of it (a grid of its own); each found where it is valid
      const auto contexts = Contexts();
      auto cache = IrradianceCache(contexts.contexts.data(), 2, 1, Accuracy);
      cache.addLevel({{floorRecord(OneW<Float4>(), One<Float>())}, {}});
      auto small = floorRecord(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()), Two<Float>());
      small.radius = static_cast<Float>(0.01);
      cache.addLevel(
          {{floorRecord(
                Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), One<Float>()), static_cast<Float>(5)
            ),
            small},
           {}},
          true
      );
      Assert::AreEqual(ASizeT{3}, cache.size(), L"records", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(3),
          irradianceAt(cache, Float4(static_cast<Float>(0.05), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-5), L"both", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(),
          irradianceAt(cache, Float4(static_cast<Float>(-0.15), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"the first only", LINE_INFO()
      );
      Assert::AreEqual(
          Two<Float>(),
          irradianceAt(cache, Float4(static_cast<Float>(3.001), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"the small one", LINE_INFO()
      );
    }

    TEST_METHOD(aLaterFramesRecordClampsTheEarlierOnes) {
      // a record of radius 10, valid 1 away; a later frame's record of radius 1 half a unit beside it bounds it to
      // 1.5 * 1.5 = 2.25, valid up to 0.45, and it isn't valid there any more
      const auto contexts = Contexts();
      auto large = floorRecord(OneW<Float4>(), One<Float>());
      large.radius = static_cast<Float>(10);
      auto cache = IrradianceCache(contexts.contexts.data(), 2, 1, Accuracy);
      cache.addLevel({{large}, {}});
      const auto away = Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), One<Float>());
      Assert::AreEqual(One<Float>(), irradianceAt(cache, away, up()), static_cast<Float>(1e-6), L"before", LINE_INFO());
      cache.addLevel(
          {{floorRecord(Float4(Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()), static_cast<Float>(5))}, {}},
          true
      );
      Assert::AreEqual(NegativeOne<Float>(), irradianceAt(cache, away, up()), L"after", LINE_INFO());
    }

    TEST_METHOD(fitsAFrameOfItsContexts) {
      const auto contexts = Contexts();
      const auto cache = IrradianceCache(contexts.contexts.data(), 2, 1, Accuracy);
      Assert::IsTrue(cache.fits(2, 1, false), L"the same", LINE_INFO());
      Assert::IsFalse(cache.fits(2, 2, false), L"other sets", LINE_INFO());
      Assert::IsFalse(cache.fits(4, 1, false), L"more contexts", LINE_INFO());
      Assert::IsFalse(cache.fits(2, 1, true), L"its contexts apart", LINE_INFO());
    }

    TEST_METHOD(aCellsRecordsBeyondEightLanesCount) {
      // 19 records in a row 0.01 apart (three blocks of lanes, the last with 3 records), irradiance 0 to 18: a query
      // at the 13th gets the mean by the weights 1 / eps - 1 / a of those valid there
      const auto contexts = Contexts();
      auto records = std::vector<IrradianceRecord>();
      for (auto i = 0; i < 19; ++i) {
        records.push_back(floorRecord(
            Float4(static_cast<Float>(0.01) * static_cast<Float>(i), Zero<Float>(), Zero<Float>(), One<Float>()),
            static_cast<Float>(i)
        ));
      }
      const auto cache = cacheOf(contexts, records);
      auto weighed = 0.0;
      auto weights = 0.0;
      for (auto i = 0; i < 19; ++i) {
        const auto error = std::max(0.01 * std::abs(i - 12), 1e-3);
        const auto weight = 1.0 / error - 1.0 / static_cast<double>(Accuracy);
        weighed += weight * i;
        weights += weight;
      }
      auto irradiance = spectral::Spectrum::zero();
      const auto coverage = cache.interpolate(
          0, Float4(static_cast<Float>(0.12), Zero<Float>(), Zero<Float>(), One<Float>()), up(), irradiance
      );
      Assert::AreEqual(weights * static_cast<double>(Accuracy), static_cast<double>(coverage), 1e-2, L"coverage",
                       LINE_INFO());
      Assert::AreEqual(weighed / weights, static_cast<double>(x1(irradiance.data)), 1e-3, L"mean", LINE_INFO());
      // the last block's lanes without a record add nothing far from the records
      Assert::AreEqual(
          NegativeOne<Float>(),
          irradianceAt(cache, Float4(static_cast<Float>(5), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          L"far away", LINE_INFO()
      );
    }

    TEST_METHOD(eachOfManyCellsFindsItsRecords) {
      // 64 records 3 apart along x (both sides of 0) and z, far beyond each other's validity: a level of more cells
      // than its least table holds; each query finds its own record's cell, the points between them none
      const auto contexts = Contexts();
      auto records = std::vector<IrradianceRecord>();
      for (auto i = 0; i < 64; ++i) {
        const auto along = static_cast<Float>(3 * (i % 8 - 4));
        const auto across = static_cast<Float>(3 * (i / 8 - 4));
        records.push_back(floorRecord(Float4(along, Zero<Float>(), across, One<Float>()), static_cast<Float>(i)));
      }
      const auto cache = cacheOf(contexts, records);
      for (auto i = 0; i < 64; ++i) {
        const auto along = static_cast<Float>(3 * (i % 8 - 4));
        const auto across = static_cast<Float>(3 * (i / 8 - 4));
        Assert::AreEqual(
            static_cast<Float>(i), irradianceAt(cache, Float4(along, Zero<Float>(), across, One<Float>()), up()),
            static_cast<Float>(1e-5), L"its record", LINE_INFO()
        );
        Assert::AreEqual(
            NegativeOne<Float>(),
            irradianceAt(cache, Float4(along + static_cast<Float>(1.5), Zero<Float>(), across, One<Float>()), up()),
            L"between", LINE_INFO()
        );
      }
    }

    TEST_METHOD(neighboursClampTheRadius) {
      // a record far too large for its neighbourhood (R 10, the one 0.5 away has R 0.5) reaches only as far as its
      // neighbour's surroundings let it: R (0.5 + 0.5) (1 + 0.5 / 0.5) = 2, valid up to 0.4
      const auto contexts = Contexts();
      auto cache = IrradianceCache(contexts.contexts.data(), 2, 1, Accuracy);
      auto large = floorRecord(OneW<Float4>(), One<Float>());
      large.radius = static_cast<Float>(10);
      auto small =
          floorRecord(Float4(Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()), static_cast<Float>(5));
      small.radius = Half<Float>();
      cache.addLevel({{large}, {}});
      Assert::AreEqual(
          One<Float>(), irradianceAt(cache, Float4(-Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"alone", LINE_INFO()
      );
      cache.addLevel({{small}, {}});
      Assert::AreEqual(
          One<Float>(),
          irradianceAt(cache, Float4(static_cast<Float>(-0.39), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"within", LINE_INFO()
      );
      Assert::AreEqual(
          NegativeOne<Float>(),
          irradianceAt(cache, Float4(static_cast<Float>(-0.41), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          L"beyond", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(5),
          irradianceAt(cache, Float4(static_cast<Float>(0.59), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"the small one", LINE_INFO()
      );
    }

    TEST_METHOD(aGapBoundsOnlyWhatIsBesideIt) {
      // a record in a gap (R 0.01) 0.5 away from one of R 10 fills little of its view: the large one keeps its R (the
      // bound is 26) and stays valid up to 2. Its own least radius of 0.1 keeps the gap's record valid up to 0.02,
      // and doesn't count for the other (as R it would bound it to 3.6, valid up to 0.72)
      const auto contexts = Contexts();
      auto cache = IrradianceCache(contexts.contexts.data(), 2, 1, Accuracy);
      auto large = floorRecord(OneW<Float4>(), One<Float>());
      large.radius = static_cast<Float>(10);
      auto gap = floorRecord(Float4(Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()), static_cast<Float>(5));
      gap.radius = static_cast<Float>(0.01);
      gap.minRadius = static_cast<Float>(0.1);
      cache.addLevel({{large, gap}, {}});
      Assert::AreEqual(static_cast<Float>(0.1), gap.validRadius(), L"valid radius", LINE_INFO());
      Assert::AreEqual(
          One<Float>(),
          irradianceAt(cache, Float4(static_cast<Float>(-1.9), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"the large one", LINE_INFO()
      );
      Assert::IsTrue(
          irradianceAt(cache, Float4(static_cast<Float>(0.505), Zero<Float>(), Zero<Float>(), One<Float>()), up())
              > OneHalf<Float>(),
          L"near the gap's", LINE_INFO()
      );
    }

    TEST_METHOD(theCapBoundsOnlyItsOwnRecord) {
      // a record of R 10 next to a later one of R 10 capped at 0.1 (a fine grid's): the capped one is valid up to
      // 0.02 only, and the first keeps its validity up to 2 (clamped by the cap, it would reach only 0.12)
      const auto contexts = Contexts();
      auto cache = IrradianceCache(contexts.contexts.data(), 2, 1, Accuracy);
      auto large = floorRecord(OneW<Float4>(), One<Float>());
      large.radius = static_cast<Float>(10);
      auto capped =
          floorRecord(Float4(Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()), static_cast<Float>(5));
      capped.radius = static_cast<Float>(10);
      capped.maxRadius = static_cast<Float>(0.1);
      cache.addLevel({{large}, {}});
      cache.addLevel({{capped}, {}});
      Assert::AreEqual(static_cast<Float>(0.1), capped.validRadius(), L"valid radius", LINE_INFO());
      Assert::AreEqual(
          One<Float>(),
          irradianceAt(cache, Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"the first", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(),
          irradianceAt(cache, Float4(static_cast<Float>(0.53), Zero<Float>(), Zero<Float>(), One<Float>()), up()),
          static_cast<Float>(1e-6), L"beyond the capped one", LINE_INFO()
      );
      Assert::IsTrue(
          irradianceAt(cache, Float4(static_cast<Float>(0.505), Zero<Float>(), Zero<Float>(), One<Float>()), up())
              > OneHalf<Float>(),
          L"near the capped one", LINE_INFO()
      );
    }

    TEST_METHOD(coverageIsTheWeightSumTimesTheAccuracy) {
      // one record at half its validity radius covers fully, nearer more, farther less
      const auto contexts = Contexts();
      const auto cache = cacheOf(contexts, {floorRecord(OneW<Float4>(), static_cast<Float>(3))});
      auto irradiance = spectral::Spectrum::zero();
      Assert::AreEqual(
          One<Float>(),
          cache.interpolate(
              0, Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), One<Float>()), up(), irradiance
          ),
          static_cast<Float>(1e-5), L"half", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(1.0 / 3.0),
          cache.interpolate(
              0, Float4(static_cast<Float>(0.15), Zero<Float>(), Zero<Float>(), One<Float>()), up(), irradiance
          ),
          static_cast<Float>(1e-5), L"three quarters", LINE_INFO()
      );
    }

    TEST_METHOD(aSetsContextsReadEachOthersRecordsAtTheirWavelengths) {
      // one set of two contexts half a wavelength step apart; a record of the first context with a ramp over the
      // wavelengths, one of the second with 2 everywhere
      const auto scene = Scene();
      auto contexts = std::vector<SpectralContext, AlignedAllocator<SpectralContext>>();
      contexts.push_back(
          scene.createSpectralContext(spectral::LAMBDA_MIN + static_cast<Float>(0.25) * spectral::DELTA_LAMBDA)
      );
      contexts.push_back(
          scene.createSpectralContext(spectral::LAMBDA_MIN + static_cast<Float>(0.75) * spectral::DELTA_LAMBDA)
      );
      auto cache = IrradianceCache(contexts.data(), 2, 2, Accuracy);
      Assert::AreEqual(One<ASizeT>(), cache.getSetCount(), L"sets", LINE_INFO());
      auto ramp = floorRecord(OneW<Float4>(), Zero<Float>());
      ramp.irradiance = spectral::Spectrum{Float8(
          Zero<Float>(), One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(4),
          static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
      )};
      auto flat =
          floorRecord(Float4(static_cast<Float>(0.3), Zero<Float>(), Zero<Float>(), One<Float>()), Two<Float>());
      flat.context = 1;
      cache.addLevel({{ramp, flat}});

      auto irradiance = spectral::Spectrum::zero();
      Assert::IsTrue(
          cache.interpolate(0, OneW<Float4>(), up(), irradiance) > Zero<Float>(), L"covers its own context", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), x2(irradiance.data), static_cast<Float>(1e-5), L"its own context", LINE_INFO());
      Assert::IsTrue(
          cache.interpolate(1, OneW<Float4>(), up(), irradiance) > Zero<Float>(), L"covers the other one", LINE_INFO()
      );
      Assert::AreEqual(OneHalf<Float>(), x2(irradiance.data), static_cast<Float>(1e-5), L"half a step up", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(7), x8(irradiance.data), static_cast<Float>(1e-5), L"the last lane holds", LINE_INFO()
      );
      // halfway between them, equally weighted
      const auto halfway = Float4(static_cast<Float>(0.15), Zero<Float>(), Zero<Float>(), One<Float>());
      Assert::IsTrue(
          cache.interpolate(0, halfway, up(), irradiance) > Zero<Float>(), L"covers the point between", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), x1(irradiance.data), static_cast<Float>(1e-5), L"mixed", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(4.5), x8(irradiance.data), static_cast<Float>(1e-5), L"mixed, last lane", LINE_INFO()
      );
    }
  };
}
