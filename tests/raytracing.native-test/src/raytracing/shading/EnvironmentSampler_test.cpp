#include "raytracing_tests.h"

#include <raytracing/shading/EnvironmentSampler.h>

#include <cmath>
#include <numbers>
#include <random>
#include <utility>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(EnvironmentSamplerTest) {
  public:
    TEST_METHOD(aUniformEnvironmentIsSampledEvenly) {
      const EnvironmentSampler sampler([](const Float4 &) { return Two<Float>(); });
      Assert::IsFalse(sampler.black(), L"bright", LINE_INFO());
      const auto uniform = One<Float>() / (static_cast<Float>(4) * std::numbers::pi_v<Float>);
      Assert::AreEqual(
          uniform,
          sampler.density(normalize3(
              Float4(static_cast<Float>(0.3), static_cast<Float>(-0.7), static_cast<Float>(0.2), Zero<Float>())
          )),
          static_cast<Float>(1e-5), L"density", LINE_INFO()
      );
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
          Assert::AreEqual(
              One<Float>(), length3(convert<Float4>(directions[lane])), static_cast<Float>(1e-5), L"unit", LINE_INFO()
          );
          Assert::AreEqual(uniform, lanes[lane], static_cast<Float>(1e-5), L"its density", LINE_INFO());
          mean += convert<Float4>(directions[lane]);
        }
      }
      Assert::AreEqual(
          Zero<Float>(), length3(mean) / static_cast<Float>(Blocks * Float8::SIZE), static_cast<Float>(0.02), L"even",
          LINE_INFO()
      );
    }

    TEST_METHOD(itSamplesWhereTheEnvironmentIsBright) {
      // bright above 30 degrees of elevation only: every sample there (or in the ring of cells across its edge, a
      // degree and a half high), its density the sampler's own
      const EnvironmentSampler sampler([](const Float4 &direction) {
        return y(direction) > Half<Float>() ? One<Float>() : Zero<Float>();
      });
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
          Assert::IsTrue(y(convert<Float4>(lanes[lane])) > static_cast<Float>(0.47), L"in the bright cap", LINE_INFO());
          Assert::AreEqual(sampled[lane], looked[lane], static_cast<Float>(1e-6), L"the same density", LINE_INFO());
        }
      }
      // the cap's solid angle 2 pi (1 - 0.5): the density its reciprocal
      Assert::AreEqual(
          One<Float>() / std::numbers::pi_v<Float>, sampler.density(OneY<Float4>()), static_cast<Float>(0.02),
          L"over the cap", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), sampler.density(-OneY<Float4>()), Zero<Float>(), L"none below", LINE_INFO());
      Assert::IsTrue(EnvironmentSampler([](const Float4 &) { return Zero<Float>(); }).black(), L"black", LINE_INFO());
    }

    TEST_METHOD(aBlackEnvironmentHasNoDensity) {
      const EnvironmentSampler sampler([](const Float4 &) { return Zero<Float>(); });
      Assert::IsTrue(sampler.black(), L"black", LINE_INFO());
      Float8 xiX, xiY;
      sequencePoints2D(sequenceOffset2D(7u), 0, xiX, xiY);
      const auto directions = LambertLobe(OneY<Float4>()).sample(xiX, xiY).directions;
      Assert::IsTrue(allTrue(sampler.density(directions) == Zero<Float8>()), L"of 8 directions", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), sampler.density(OneY<Float4>()), L"of one", LINE_INFO());
    }

    TEST_METHOD(itsMeanLuminanceIsThatOverAllDirections) {
      const EnvironmentSampler sky([](const Float4 &direction) {
        return y(direction) > Zero<Float>() ? static_cast<Float>(3) : One<Float>();
      });
      Assert::AreEqual(Two<Float>(), sky.meanLuminance(), static_cast<Float>(1e-4), L"3 above, 1 below", LINE_INFO());
      const EnvironmentSampler black([](const Float4 &) { return Zero<Float>(); });
      Assert::AreEqual(Zero<Float>(), black.meanLuminance(), L"black", LINE_INFO());
    }

    TEST_METHOD(itsGridIsAsFineAsTheImage) {
      const auto columns = [](const ASizeT texelsPerTurn) {
        return EnvironmentSampler([](const Float4 &) { return One<Float>(); }, texelsPerTurn).columnCount();
      };
      Assert::AreEqual(EnvironmentSampler::MinColumns, columns(100), L"a coarse image", LINE_INFO());
      Assert::AreEqual(ASizeT{1002}, columns(1001), L"its texels, an even number", LINE_INFO());
      Assert::AreEqual(EnvironmentSampler::MaxColumns, columns(5000), L"a fine image", LINE_INFO());
    }

    TEST_METHOD(itFindsABrightSpotOfOneTexel) {
      // a sun a texel of an image of 8192 x 4096 wide (a sixteenth of a cell) in a dim sky: half the light from it, so
      // half the samples go to its cells, whose density is that per their solid angle
      const auto Texel = Two<Float>() * Pi<Float>() / static_cast<Float>(8192);
      const auto sun = normalize3(
          Float4(static_cast<Float>(0.6), static_cast<Float>(0.3), static_cast<Float>(-0.74), Zero<Float>())
      );
      const auto solidAngle = std::numbers::pi_v<Float> * Texel * Texel;
      const auto sky = One<Float>();
      const auto bright = static_cast<Float>(4) * std::numbers::pi_v<Float> * sky / solidAngle;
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
          towardsSun += length3(convert<Float4>(lane) - sun) < static_cast<Float>(0.02) ? 1 : 0;
        }
      }
      Assert::AreEqual(
          Half<Float>(), static_cast<Float>(towardsSun) / static_cast<Float>(Blocks * Float8::SIZE),
          static_cast<Float>(0.1), L"half of the samples", LINE_INFO()
      );
    }

    // A sun in a sky of radiance 1 with as much light as the sky, 4 pi: brightest in its middle and falling evenly to
    // the sky's radiance two texels of an image of 8192 x 4096 from it (a cone's volume: a third of its cylinder's)
    static Float4 sunDirection() {
      return normalize3(
          Float4(static_cast<Float>(0.6), static_cast<Float>(0.3), static_cast<Float>(-0.74), Zero<Float>())
      );
    }

    static EnvironmentSampler sunnySky(const Float4 &sun = sunDirection()) {
      const auto Texel = Two<Float>() * Pi<Float>() / static_cast<Float>(8192);
      const auto bright = static_cast<Float>(3) / (Texel * Texel);
      return EnvironmentSampler(
          [=](const Float4 &direction) {
            return One<Float>()
                + bright * std::max(One<Float>() - length3(direction - sun) / (Two<Float>() * Texel), Zero<Float>());
          },
          8192
      );
    }

    TEST_METHOD(theRestsDensityLeavesThePeaksOut) {
      // what the rest's samples are taken by, for any direction (a portal's): the density of all cells, but none in
      // the peaks' cells; without peaks the density itself
      const auto sampler = sunnySky();
      for (ASizeT block = 0; block < 64; ++block) {
        Float8 xiX, xiY, peakDensities, restDensities, peaks;
        sequencePoints2D(sequenceOffset2D(11u), block * Float8::SIZE, xiX, xiY);
        const auto toPeaks = sampler.samplePeaks(xiX, xiY, peakDensities, peaks);
        const auto toRest = sampler.sampleRest(xiX, xiY, restDensities);
        Assert::IsTrue(allTrue(sampler.restDensity(toPeaks) == Zero<Float8>()), L"none at the sun", LINE_INFO());
        Assert::IsTrue(
            allTrue(abs(sampler.restDensity(toRest) - restDensities) <= static_cast<Float>(1e-4) * restDensities),
            L"the rest's densities", LINE_INFO()
        );
      }
      const EnvironmentSampler gradient([](const Float4 &direction) { return One<Float>() + y(direction); });
      Float8 xiX, xiY, densities;
      sequencePoints2D(sequenceOffset2D(11u), 0, xiX, xiY);
      const auto directions = gradient.sampleRest(xiX, xiY, densities);
      Assert::IsTrue(allTrue(gradient.restDensity(directions) == gradient.density(directions)), L"all", LINE_INFO());
      Assert::IsTrue(allTrue(gradient.restDensity(directions) > Zero<Float8>()), L"some light", LINE_INFO());
    }

    TEST_METHOD(aSunIsKeptApartAsPeaks) {
      // half the light in a cell or two: peaks, whose samples all go to the sun, the rest's all elsewhere, both with
      // the densities of all cells
      const auto sampler = sunnySky();
      const auto sun = sunDirection();
      Assert::IsTrue(sampler.hasPeaks(), L"peaks", LINE_INFO());
      Assert::AreEqual(Half<Float>(), sampler.peakShare(), static_cast<Float>(0.05), L"half the light", LINE_INFO());
      for (ASizeT block = 0; block < 64; ++block) {
        Float8 xiX, xiY, peakDensities, restDensities, peaks;
        sequencePoints2D(sequenceOffset2D(11u), block * Float8::SIZE, xiX, xiY);
        const auto toPeaks = sampler.samplePeaks(xiX, xiY, peakDensities, peaks);
        const auto toRest = sampler.sampleRest(xiX, xiY, restDensities);
        Assert::IsTrue(
            allTrue(abs(peakDensities - sampler.density(toPeaks)) <= static_cast<Float>(1e-4) * peakDensities),
            L"the peaks' densities", LINE_INFO()
        );
        Assert::IsTrue(
            allTrue(abs(restDensities - sampler.density(toRest)) <= static_cast<Float>(1e-4) * restDensities),
            L"the rest's densities", LINE_INFO()
        );
        Assert::IsTrue(
            allTrue((peaks >= Zero<Float8>()) & (peaks < Float8(static_cast<Float>(EnvironmentSampler::MaxPeakCells)))),
            L"a peak each", LINE_INFO()
        );
        Assert::IsTrue(allTrue(peakDensities > static_cast<Float>(100) * restDensities), L"far brighter", LINE_INFO());
        Float3 lanes[Float8::SIZE];
        store(toPeaks, lanes);
        for (const auto &lane : lanes) {
          Assert::IsTrue(length3(convert<Float4>(lane) - sun) < static_cast<Float>(0.01), L"at the sun", LINE_INFO());
        }
        store(toRest, lanes);
        for (const auto &lane : lanes) {
          Assert::IsTrue(length3(convert<Float4>(lane) - sun) > static_cast<Float>(0.001), L"elsewhere", LINE_INFO());
        }
      }
      // smooth and evenly bright environments have none
      Assert::IsFalse(EnvironmentSampler([](const Float4 &) { return One<Float>(); }).hasPeaks(), L"even", LINE_INFO());
      Assert::IsFalse(
          EnvironmentSampler([](const Float4 &direction) { return One<Float>() + y(direction); }).hasPeaks(),
          L"a gradient", LINE_INFO()
      );
      // nor one whose only light is its peak: nothing else to sample
      Assert::IsFalse(
          EnvironmentSampler([&](const Float4 &direction) {
            return length3(direction - sun) < static_cast<Float>(0.01) ? One<Float>() : Zero<Float>();
          }).hasPeaks(),
          L"a sun alone", LINE_INFO()
      );
    }

    TEST_METHOD(peaksThatHoldAllTheLightAreNoneApart) {
      // a few small suns and nothing else: their sum and the cells' are rounded in different orders, and a rest that is
      // only the difference has no cell to sample
      std::mt19937 random(5);
      std::uniform_real_distribution<double> uniform(-1.0, 1.0);
      for (auto sky = 0; sky < 20; ++sky) {
        std::vector<std::pair<Float4, Float>> suns;
        for (auto sun = 0; sun < 5; ++sun) {
          suns.emplace_back(
              normalize3(Float4(
                  static_cast<Float>(uniform(random)), static_cast<Float>(uniform(random)),
                  static_cast<Float>(uniform(random)), Zero<Float>()
              )),
              static_cast<Float>(2.0 + uniform(random))
          );
        }
        const EnvironmentSampler sampler([&suns](const Float4 &direction) {
          auto light = Zero<Float>();
          for (const auto &[sun, brightness] : suns) {
            light += length3(direction - sun) < static_cast<Float>(0.02) ? brightness : Zero<Float>();
          }
          return light;
        });
        // with peaks apart the rest is the cells beside them, without them all cells: its samples shine either way
        Float8 xiX, xiY, densities;
        sequencePoints2D(sequenceOffset2D(3u), 0, xiX, xiY);
        const auto toRest = sampler.sampleRest(xiX, xiY, densities);
        Assert::IsTrue(allTrue(densities > Zero<Float8>()), L"cells that shine", LINE_INFO());
        Assert::IsTrue(allTrue(sampler.density(toRest) > Zero<Float8>()), L"where they lie", LINE_INFO());
      }
    }

    TEST_METHOD(aSunAtAPoleIsKeptApartToo) {
      // straight above and straight below, where the grid's rings have four cells: half the light in its peaks, whose
      // samples go to it, their densities those of their directions, and its light on a surface facing it
      const auto light = static_cast<Float>(4) * std::numbers::pi_v<Float>;
      for (const auto &sun : {OneY<Float4>(), -OneY<Float4>()}) {
        const auto sampler = sunnySky(sun);
        Assert::IsTrue(sampler.hasPeaks(), L"peaks", LINE_INFO());
        Assert::AreEqual(Half<Float>(), sampler.peakShare(), static_cast<Float>(0.05), L"half the light", LINE_INFO());
        EnvironmentSampler::PeakValues cosines;
        Assert::AreEqual(
            light, sampler.peakIrradiance(sun, sun, cosines), static_cast<Float>(0.05) * light, L"its light",
            LINE_INFO()
        );
        for (ASizeT block = 0; block < 16; ++block) {
          Float8 xiX, xiY, densities, peaks;
          sequencePoints2D(sequenceOffset2D(13u), block * Float8::SIZE, xiX, xiY);
          const auto toPeaks = sampler.samplePeaks(xiX, xiY, densities, peaks);
          Assert::IsTrue(
              allTrue(abs(densities - sampler.density(toPeaks)) <= static_cast<Float>(1e-4) * densities),
              L"the peaks' densities", LINE_INFO()
          );
          Float3 lanes[Float8::SIZE];
          store(toPeaks, lanes);
          for (const auto &lane : lanes) {
            Assert::IsTrue(length3(convert<Float4>(lane) - sun) < static_cast<Float>(0.01), L"at the sun", LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(thePeaksIrradianceIsTheirLightByTheCosine) {
      // the sun's light is the sky's, 4 pi facing it; by the cosine on a tilted surface, none on one turned away or
      // seen from behind
      const auto sampler = sunnySky();
      const auto sun = sunDirection();
      const auto light = static_cast<Float>(4) * std::numbers::pi_v<Float>;
      EnvironmentSampler::PeakValues cosines;
      Assert::AreEqual(
          light, sampler.peakIrradiance(sun, sun, cosines), static_cast<Float>(0.05) * light, L"facing it", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), cosines[0], static_cast<Float>(1e-3), L"its cosine", LINE_INFO());
      const auto tilted =
          normalize3(sun + normalize3(cross3(sun, OneY<Float4>())) * Float4(std::sqrt(static_cast<Float>(3))));
      Assert::AreEqual(
          Half<Float>() * light, sampler.peakIrradiance(tilted, tilted, cosines), static_cast<Float>(0.05) * light,
          L"at 60 degrees", LINE_INFO()
      );
      Assert::AreEqual(Half<Float>(), cosines[0], static_cast<Float>(0.01), L"that cosine", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), sampler.peakIrradiance(-sun, -sun, cosines), L"turned away", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), cosines[0], L"no cosine", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), sampler.peakIrradiance(sun, -sun, cosines), L"from behind", LINE_INFO());
    }

    TEST_METHOD(itsIrradianceIsTheCosineWeighedIntegral) {
      // radiance 1 from all directions: pi on every surface; from the upper hemisphere only: pi facing up, none facing
      // down, half of it on an upright surface
      const EnvironmentSampler uniform([](const Float4 &) { return One<Float>(); });
      const auto pi = std::numbers::pi_v<Float>;
      for (const auto &normal :
           {OneY<Float4>(), -OneZ<Float4>(),
            normalize3(Float4(static_cast<Float>(0.3), static_cast<Float>(-0.7), static_cast<Float>(0.2), Zero<Float>()))}) {
        Assert::AreEqual(pi, uniform.irradiance(normal), static_cast<Float>(1e-3) * pi, L"all around", LINE_INFO());
      }
      const EnvironmentSampler sky([](const Float4 &direction) {
        return y(direction) > Zero<Float>() ? One<Float>() : Zero<Float>();
      });
      Assert::AreEqual(pi, sky.irradiance(OneY<Float4>()), static_cast<Float>(1e-3) * pi, L"facing up", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), sky.irradiance(-OneY<Float4>()), static_cast<Float>(1e-6), L"down", LINE_INFO());
      Assert::AreEqual(
          Half<Float>() * pi, sky.irradiance(OneX<Float4>()), static_cast<Float>(1e-3) * pi, L"upright", LINE_INFO()
      );
      // a column count that isn't a multiple of 8 (the last block's lanes beyond it count nothing)
      const EnvironmentSampler odd([](const Float4 &) { return One<Float>(); }, 1002);
      Assert::AreEqual(pi, odd.irradiance(OneZ<Float4>()), static_cast<Float>(1e-3) * pi, L"1002 columns", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), EnvironmentSampler([](const Float4 &) { return Zero<Float>(); }).irradiance(OneY<Float4>()),
          Zero<Float>(), L"black", LINE_INFO()
      );
    }
  };
}
