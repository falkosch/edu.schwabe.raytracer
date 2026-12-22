#include "raytracing_tests.h"

#include <raytracing/common/noise/NoiseGenerator.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/shaders/NoiseGeneratorMap.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace raytracer::test {
  TEST_CLASS(NoiseGeneratorMapTest) {
    // Returns `value` where x of the sample point lies in [low, high), else 0, so that a test picks the octaves by
    // their frequency: octave i samples at 2^i times the texture coordinates
    class BandNoiseGenerator final : public NoiseGenerator {
      Float low;
      Float high;
      Float value;
      Float standardDeviation;

    public:
      BandNoiseGenerator(
          const Float lowIn, const Float highIn, const Float valueIn, const Float deviationIn = One<Float>()
      )
          : low(lowIn), high(highIn), value(valueIn), standardDeviation(deviationIn) {
      }

      [[nodiscard]] Float noise(Float) const noexcept override {
        return Zero<Float>();
      }

      [[nodiscard]] Float noise(const Float4 &) const noexcept override {
        return Zero<Float>();
      }

      [[nodiscard]] Float noise2(const Float4 &) const noexcept override {
        return Zero<Float>();
      }

      [[nodiscard]] Float noise3(const Float4 &v) const noexcept override {
        return x(v) >= low && x(v) < high ? value : Zero<Float>();
      }

      [[nodiscard]] Float noise4(const Float4 &) const noexcept override {
        return Zero<Float>();
      }

      [[nodiscard]] Float deviation() const noexcept override {
        return standardDeviation;
      }
    };

    template <ASizeT Octaves>
    static Float4 sampleAt(const NoiseGenerator &generator, const Float u) {
      const NoiseGeneratorMap<Octaves> map{generator};
      const SceneObject object{"test"};
      FacetIntersection intersection{};
      intersection.texCoords = Float4{u, Zero<Float>(), Zero<Float>(), One<Float>()};
      return map.sample(object, intersection);
    }

    // The map's output for a sum of weighted octaves of a generator of deviation 1: around the middle grey by the
    // contrast per the octaves' summed deviation
    template <ASizeT Octaves>
    static Float mapped(const Float sum) {
      using Map = NoiseGeneratorMap<Octaves>;
      auto squaredWeights = Zero<Float>();
      auto weight = One<Float>();
      for (ASizeT i = 0; i < Octaves; ++i) {
        squaredWeights += weight * weight;
        weight *= Map::Gain;
      }
      return std::clamp(Half<Float>() + Map::Contrast * sum / std::sqrt(squaredWeights), Zero<Float>(), One<Float>());
    }

  public:
    TEST_METHOD(oneOctaveMapsTheNoiseAroundTheMiddleGrey) {
      const BandNoiseGenerator generator{static_cast<Float>(-1000), static_cast<Float>(1000), static_cast<Float>(0.4)};

      const auto sample = sampleAt<1>(generator, static_cast<Float>(0.3));

      Assert::AreEqual(
          Half<Float>() + NoiseGeneratorMap<1>::Contrast * static_cast<Float>(0.4), x(sample), static_cast<Float>(1e-5),
          L"x", LINE_INFO()
      );
      Assert::AreEqual(x(sample), y(sample), static_cast<Float>(1e-6), L"y", LINE_INFO());
      Assert::AreEqual(x(sample), z(sample), static_cast<Float>(1e-6), L"z", LINE_INFO());
      Assert::AreEqual(One<Float>(), w(sample), static_cast<Float>(1e-6), L"w", LINE_INFO());
    }

    TEST_METHOD(keepsASharedGeneratorForAsLongAsItSamplesIt) {
      // the scene compiler's generators go with the last shader that samples them
      auto generator = std::make_shared<const BandNoiseGenerator>(
          static_cast<Float>(-1000), static_cast<Float>(1000), static_cast<Float>(0.4)
      );
      const std::weak_ptr<const NoiseGenerator> watched = generator;
      {
        const NoiseGeneratorMap<1> map{std::move(generator)};
        Assert::IsFalse(watched.expired(), L"kept by the map", LINE_INFO());

        const SceneObject object{"test"};
        FacetIntersection intersection{};
        intersection.texCoords = Float4{static_cast<Float>(0.3), Zero<Float>(), Zero<Float>(), One<Float>()};
        Assert::AreEqual(
            Half<Float>() + NoiseGeneratorMap<1>::Contrast * static_cast<Float>(0.4),
            x(map.sample(object, intersection)), static_cast<Float>(1e-5), L"samples it", LINE_INFO()
        );
      }
      Assert::IsTrue(watched.expired(), L"gone with the map", LINE_INFO());
    }

    TEST_METHOD(theGeneratorsDeviationSetsTheContrast) {
      // half the deviation: the same value reaches twice as far from the middle grey
      const BandNoiseGenerator generator{
          static_cast<Float>(-1000), static_cast<Float>(1000), static_cast<Float>(0.4), Half<Float>()
      };

      const auto sample = sampleAt<1>(generator, static_cast<Float>(0.3));

      Assert::AreEqual(
          Half<Float>() + NoiseGeneratorMap<1>::Contrast * static_cast<Float>(0.8), x(sample), static_cast<Float>(1e-5),
          L"twice as far", LINE_INFO()
      );
    }

    TEST_METHOD(clampsToZeroOne) {
      const BandNoiseGenerator bright{static_cast<Float>(-1000), static_cast<Float>(1000), static_cast<Float>(10)};
      const BandNoiseGenerator dark{static_cast<Float>(-1000), static_cast<Float>(1000), static_cast<Float>(-10)};

      Assert::AreEqual(
          One<Float>(), x(sampleAt<4>(bright, static_cast<Float>(0.3))), static_cast<Float>(1e-6), L"white", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), x(sampleAt<4>(dark, static_cast<Float>(0.3))), static_cast<Float>(1e-6), L"black", LINE_INFO()
      );
    }

    TEST_METHOD(coarsestOctaveHasTheFullWeight) {
      // Only the base frequency (x = 0.3) lies in the band; octave 1 samples at 0.6
      const BandNoiseGenerator generator{Zero<Float>(), Half<Float>(), static_cast<Float>(0.2)};

      const auto sample = sampleAt<8>(generator, static_cast<Float>(0.3));

      Assert::AreEqual(
          mapped<8>(static_cast<Float>(0.2)), x(sample), static_cast<Float>(1e-5), L"weight 1", LINE_INFO()
      );
    }

    TEST_METHOD(finestOctaveHasTheSmallestWeight) {
      // Only octave 7 (x = 0.3 * 128 = 38.4) lies in the band; octave 6 samples at 19.2
      const BandNoiseGenerator generator{static_cast<Float>(30), static_cast<Float>(50), static_cast<Float>(0.2)};

      const auto sample = sampleAt<8>(generator, static_cast<Float>(0.3));

      const auto gain = NoiseGeneratorMap<8>::Gain;
      Assert::AreEqual(
          mapped<8>(static_cast<Float>(0.2) * std::pow(gain, static_cast<Float>(7))), x(sample),
          static_cast<Float>(1e-5), L"weight Gain^7", LINE_INFO()
      );
    }

    TEST_METHOD(octaveWeightsFallByTheGain) {
      // Octaves 1 and 2 (x = 0.6 and 1.2) lie in the band
      const BandNoiseGenerator generator{Half<Float>(), OneHalf<Float>(), static_cast<Float>(0.2)};

      const auto sample = sampleAt<8>(generator, static_cast<Float>(0.3));

      const auto gain = NoiseGeneratorMap<8>::Gain;
      Assert::AreEqual(
          mapped<8>(static_cast<Float>(0.2) * (gain + gain * gain)), x(sample), static_cast<Float>(1e-5),
          L"weights Gain + Gain^2", LINE_INFO()
      );
    }

    TEST_METHOD(theSumDividesByTheOctavesSummedDeviation) {
      // the same value in every octave, as fully correlated octaves: the octaves' summed deviation keeps a sum of
      // independent octaves at the contrast of one, so correlated ones reach further, by their weights' sum per root
      const BandNoiseGenerator generator{static_cast<Float>(-1000), static_cast<Float>(1000), static_cast<Float>(0.1)};

      const auto one = x(sampleAt<1>(generator, static_cast<Float>(0.3))) - Half<Float>();
      const auto eight = x(sampleAt<8>(generator, static_cast<Float>(0.3))) - Half<Float>();

      auto sum = Zero<Float>(), squares = Zero<Float>(), weight = One<Float>();
      for (int i = 0; i < 8; ++i) {
        sum += weight;
        squares += weight * weight;
        weight *= NoiseGeneratorMap<8>::Gain;
      }
      Assert::AreEqual(
          one * sum / std::sqrt(squares), eight, static_cast<Float>(1e-5), L"correlated octaves", LINE_INFO()
      );
    }
  };
}
