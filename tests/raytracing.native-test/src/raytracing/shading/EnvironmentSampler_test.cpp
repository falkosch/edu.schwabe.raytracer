#include "raytracing_tests.h"

#include <raytracing/shading/EnvironmentSampler.h>
#include <raytracing/shading/sampling.h>

#include <cmath>
#include <numbers>

namespace raytracer::test {
  TEST_CLASS(EnvironmentSamplerTest) {
  public:
    TEST_METHOD(aUniformEnvironmentIsSampledEvenly) {
      const EnvironmentSampler sampler([](const Float4 &) { return 2.0f; });
      Assert::IsFalse(sampler.black(), L"bright", LINE_INFO());
      const auto uniform = 1.0f / (4.0f * std::numbers::pi_v<Float>);
      Assert::AreEqual(uniform, sampler.density(normalize3(Float4(0.3f, -0.7f, 0.2f, 0.0f))), 1e-5f, L"density",
                       LINE_INFO());
      // the samples' mean direction near 0, their densities the uniform one
      auto mean = Zero<Float4>();
      constexpr ASizeT Blocks = 256;
      for (ASizeT block = 0; block < Blocks; ++block) {
        Float8 xiX, xiY, densities;
        sequencePoints2D(sequenceOffset2D(3u), block * Float8::SIZE, xiX, xiY);
        Float3 directions[Float8::SIZE];
        store(sampler.sample(xiX, xiY, densities), directions);
        alignas(YMM_ALIGNMENT) Float lanes[Float8::SIZE];
        store(densities, lanes);
        for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
          Assert::AreEqual(1.0f, length3(convert<Float4>(directions[lane])), 1e-5f, L"unit", LINE_INFO());
          Assert::AreEqual(uniform, lanes[lane], 1e-5f, L"its density", LINE_INFO());
          mean += convert<Float4>(directions[lane]);
        }
      }
      Assert::AreEqual(0.0f, length3(mean) / static_cast<Float>(Blocks * Float8::SIZE), 0.02f, L"even", LINE_INFO());
    }

    TEST_METHOD(itSamplesWhereTheEnvironmentIsBright) {
      // bright above 30 degrees of elevation only: every sample there, its density the sampler's own
      const EnvironmentSampler sampler([](const Float4 &direction) { return y(direction) > 0.5f ? 1.0f : 0.0f; });
      for (ASizeT block = 0; block < 64; ++block) {
        Float8 xiX, xiY, densities;
        sequencePoints2D(sequenceOffset2D(5u), block * Float8::SIZE, xiX, xiY);
        const auto directions = sampler.sample(xiX, xiY, densities);
        Float3 lanes[Float8::SIZE];
        store(directions, lanes);
        alignas(YMM_ALIGNMENT) Float sampled[Float8::SIZE];
        alignas(YMM_ALIGNMENT) Float looked[Float8::SIZE];
        store(densities, sampled);
        store(sampler.density(directions), looked);
        for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
          Assert::IsTrue(y(convert<Float4>(lanes[lane])) > 0.49f, L"in the bright cap", LINE_INFO());
          Assert::AreEqual(sampled[lane], looked[lane], 1e-6f, L"the same density", LINE_INFO());
        }
      }
      // the cap's solid angle 2 pi (1 - 0.5): the density its reciprocal
      Assert::AreEqual(1.0f / std::numbers::pi_v<Float>, sampler.density(OneY<Float4>()), 0.02f, L"over the cap",
                       LINE_INFO());
      Assert::AreEqual(0.0f, sampler.density(-OneY<Float4>()), 0.0f, L"none below", LINE_INFO());
      Assert::IsTrue(EnvironmentSampler([](const Float4 &) { return 0.0f; }).black(), L"black", LINE_INFO());
    }

    TEST_METHOD(itsGridIsAsFineAsTheImage) {
      const auto columns = [](const ASizeT texelsPerTurn) {
        return EnvironmentSampler([](const Float4 &) { return 1.0f; }, texelsPerTurn).columnCount();
      };
      Assert::AreEqual(EnvironmentSampler::MinColumns, columns(100), L"a coarse image", LINE_INFO());
      Assert::AreEqual(ASizeT{1002}, columns(1001), L"its texels, an even number", LINE_INFO());
      Assert::AreEqual(EnvironmentSampler::MaxColumns, columns(5000), L"a fine image", LINE_INFO());
    }

    TEST_METHOD(itFindsABrightSpotOfOneTexel) {
      // a sun a texel of an image of 8192 x 4096 wide (a sixteenth of a cell) in a dim sky: half the light from it, so
      // half the samples go to its cells, whose density is that per their solid angle
      constexpr auto Texel = 2.0f * std::numbers::pi_v<Float> / 8192.0f;
      const auto sun = normalize3(Float4(0.6f, 0.3f, -0.74f, 0.0f));
      const auto solidAngle = std::numbers::pi_v<Float> * Texel * Texel;
      const auto sky = 1.0f;
      const auto bright = 4.0f * std::numbers::pi_v<Float> * sky / solidAngle;
      const EnvironmentSampler sampler(
          [&](const Float4 &direction) { return length3(direction - sun) < Texel ? bright : sky; }, 8192
      );
      ASizeT towardsSun = 0;
      constexpr ASizeT Blocks = 512;
      for (ASizeT block = 0; block < Blocks; ++block) {
        Float8 xiX, xiY, densities;
        sequencePoints2D(sequenceOffset2D(9u), block * Float8::SIZE, xiX, xiY);
        Float3 lanes[Float8::SIZE];
        store(sampler.sample(xiX, xiY, densities), lanes);
        for (const auto &lane : lanes) {
          towardsSun += length3(convert<Float4>(lane) - sun) < 0.02f ? 1 : 0;
        }
      }
      Assert::AreEqual(0.5f, static_cast<Float>(towardsSun) / static_cast<Float>(Blocks * Float8::SIZE), 0.1f,
                       L"half of the samples", LINE_INFO());
    }
  };
}
