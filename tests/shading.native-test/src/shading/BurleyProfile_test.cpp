#include "shading_tests.h"

#include <array>
#include <cmath>

namespace shading::test {
  TEST_CLASS(BurleyProfileTest) {
    using SpectralVector = Float8;

    // The cdf of the uncut profile at the radius, in widths: 1 - e^-r / 4 - 3 e^(-r / 3) / 4
    static double cdf(const double radius) {
      return 1.0 - 0.25 * std::exp(-radius) - 0.75 * std::exp(-radius / 3.0);
    }

  public:
    TEST_METHOD(scaleFollowsTheFitForDiffuseTransmission) {
      // 1.9 - A + 3.5 (A - 0.8)^2
      alignas(YMM_ALIGNMENT) const Float albedos[SpectralVector::SIZE] = {
          Zero<Float>(), static_cast<Float>(0.2), Half<Float>(), static_cast<Float>(0.8),
          One<Float>(), Two<Float>(), NegativeOne<Float>(), static_cast<Float>(0.9)
      };
      const auto expected = std::array{
          static_cast<Float>(4.14), static_cast<Float>(2.96), static_cast<Float>(1.715), static_cast<Float>(1.1),
          static_cast<Float>(1.04), static_cast<Float>(1.04), static_cast<Float>(4.14), static_cast<Float>(1.035)
      };
      alignas(YMM_ALIGNMENT) Float scales[SpectralVector::SIZE];
      store(BurleyProfile::scale(SpectralVector(albedos)), scales);
      for (auto lane = Zero<ASizeT>(); lane < SpectralVector::SIZE; ++lane) {
        Assert::AreEqual(expected[lane], scales[lane], static_cast<Float>(1e-5), L"s(A), A within [0, 1]", LINE_INFO());
      }
    }

    TEST_METHOD(widthsAreTheMeanFreePathsPerScale) {
      const auto profile =
          BurleyProfile(SpectralVector(static_cast<Float>(0.8)), SpectralVector(static_cast<Float>(0.22)));
      Assert::IsTrue(profile.scatters(), L"scatters", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.2), x1(profile.widths), static_cast<Float>(1e-6), L"l / 1.1", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3.2), profile.reach(), static_cast<Float>(1e-5), L"16 widths", LINE_INFO());
    }

    TEST_METHOD(noMeanFreePathDoesNotScatter) {
      const auto none = BurleyProfile(SpectralVector(Half<Float>()), Zero<SpectralVector>());
      Assert::IsFalse(none.scatters(), L"no width", LINE_INFO());
      const auto negative = BurleyProfile(SpectralVector(Half<Float>()), NegativeOne<SpectralVector>());
      Assert::IsFalse(negative.scatters(), L"a negative length is none", LINE_INFO());
    }

    TEST_METHOD(aNarrowWidthIsKeptAtAShareOfTheWidest) {
      alignas(YMM_ALIGNMENT) const Float paths[SpectralVector::SIZE] = {1, 0, 1, 1, 1, 1, 1, 1};
      const auto profile = BurleyProfile(SpectralVector(static_cast<Float>(0.8)), SpectralVector(paths));
      alignas(YMM_ALIGNMENT) Float widths[SpectralVector::SIZE];
      store(profile.widths, widths);
      Assert::AreEqual(widths[0] / static_cast<Float>(256), widths[1], widths[0] * static_cast<Float>(1e-6),
                       L"1 / 256 of the widest", LINE_INFO());
    }

    TEST_METHOD(profileIntegratesToOneOverThePlane) {
      // the albedo comes with the diffusion: the integral of 2 pi r R(r) up to the cut is 1, whatever the width
      for (const auto albedo : std::array{
          static_cast<Float>(0.1), Half<Float>(), static_cast<Float>(0.8), static_cast<Float>(0.95)
      }) {
        for (const auto meanFreePath : std::array{
            static_cast<Float>(0.01), static_cast<Float>(0.3), static_cast<Float>(5)
        }) {
          const auto profile = BurleyProfile(SpectralVector(albedo), SpectralVector(meanFreePath));
          const auto reach = static_cast<double>(profile.reach());
          constexpr auto steps = 20000;
          auto sum = 0.0;
          for (auto i = 0; i < steps; ++i) {
            const auto r = (i + 0.5) * reach / steps;
            sum += 2.0 * 3.14159265358979 * r * static_cast<double>(x1(profile.evaluate(static_cast<Float>(r))));
          }
          Assert::AreEqual(1.0, sum * reach / steps, 1e-3, L"integral", LINE_INFO());
        }
      }
    }

    TEST_METHOD(profileIsCutOffAtItsReach) {
      const auto profile = BurleyProfile(SpectralVector(static_cast<Float>(0.8)), SpectralVector(One<Float>()));
      Assert::IsTrue(x1(profile.evaluate(profile.reach() * static_cast<Float>(0.999))) > Zero<Float>(), L"within",
                     LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x1(profile.evaluate(profile.reach() * static_cast<Float>(1.001))), L"beyond",
                       LINE_INFO());
    }

    TEST_METHOD(profileFallsWithTheDistance) {
      const auto profile = BurleyProfile(SpectralVector(Half<Float>()), SpectralVector(One<Float>()));
      auto last = x1(profile.evaluate(static_cast<Float>(0.001)));
      for (auto i = 1; i < 100; ++i) {
        const auto value = x1(profile.evaluate(static_cast<Float>(i) * static_cast<Float>(0.05)));
        Assert::IsTrue(value < last, L"falls", LINE_INFO());
        last = value;
      }
    }

    TEST_METHOD(sampledRadiiFollowTheProfilesDistribution) {
      // the share of the cut profile within the radius of xi is xi, for widths that differ by lane
      alignas(YMM_ALIGNMENT) const Float widths[Float8::SIZE] = {1, 2, 3, 4, 5, 6, 7, 8};
      const auto scaled = std::array{
          One<Float>(), Half<Float>(), static_cast<Float>(0.25), static_cast<Float>(0.125), static_cast<Float>(0.01),
          static_cast<Float>(10), static_cast<Float>(100), One<Float>()
      };
      alignas(YMM_ALIGNMENT) Float laneWidths[Float8::SIZE];
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
        laneWidths[lane] = widths[lane] * scaled[lane];
      }
      constexpr auto n = 257;
      for (auto i = 0; i < n; ++i) {
        const auto xi = (static_cast<Float>(i) + Half<Float>()) / static_cast<Float>(n);
        alignas(YMM_ALIGNMENT) Float radii[Float8::SIZE];
        store(BurleyProfile::sampleRadii(Float8(laneWidths), Float8(xi)), radii);
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
          const auto inWidths = static_cast<double>(radii[lane]) / static_cast<double>(laneWidths[lane]);
          Assert::IsTrue(inWidths >= 0.0 && inWidths <= 16.0, L"within the cut", LINE_INFO());
          Assert::AreEqual(
              static_cast<double>(xi), cdf(inWidths) / static_cast<double>(BurleyProfile::TruncatedShare), 2e-4,
              L"cdf of the radius", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(radiiOfTheMeanProfileAreItsQuantiles) {
      // widths that differ by wavelength: the share of the mean profile within the radius of xi is xi
      alignas(YMM_ALIGNMENT) const Float paths[SpectralVector::SIZE] = {8, 7, 6, 5, 4, 3, 2, 1};
      const auto profile = BurleyProfile(SpectralVector(Half<Float>()), SpectralVector(paths));
      alignas(YMM_ALIGNMENT) Float widths[SpectralVector::SIZE];
      store(profile.widths, widths);
      alignas(YMM_ALIGNMENT) const Float xis[Float8::SIZE] = {
          static_cast<Float>(0.001), static_cast<Float>(0.05), static_cast<Float>(0.3), Half<Float>(),
          static_cast<Float>(0.7), static_cast<Float>(0.9), static_cast<Float>(0.99), static_cast<Float>(0.9999)
      };
      alignas(YMM_ALIGNMENT) Float radii[Float8::SIZE];
      store(profile.sampleRadii(Float8(xis)), radii);
      for (auto sample = Zero<ASizeT>(); sample < Float8::SIZE; ++sample) {
        auto share = 0.0;
        for (const auto width : widths) {
          const auto inWidths = static_cast<double>(radii[sample]) / static_cast<double>(width);
          share += inWidths < 16.0 ? cdf(inWidths) / static_cast<double>(BurleyProfile::TruncatedShare) : 1.0;
        }
        Assert::AreEqual(static_cast<double>(xis[sample]), share / 8.0, 1e-5, L"mean cdf of the radius", LINE_INFO());
        Assert::IsTrue(radii[sample] >= Zero<Float>() && radii[sample] <= profile.reach(), L"within the reach",
                       LINE_INFO());
      }
    }

    TEST_METHOD(radiiOfEqualWidthsAreTheOneProfiles) {
      const auto profile = BurleyProfile(SpectralVector(static_cast<Float>(0.8)), SpectralVector(One<Float>()));
      alignas(YMM_ALIGNMENT) const Float xis[Float8::SIZE] = {
          static_cast<Float>(0.01), static_cast<Float>(0.1), static_cast<Float>(0.25), Half<Float>(),
          static_cast<Float>(0.6), static_cast<Float>(0.8), static_cast<Float>(0.95), static_cast<Float>(0.999)
      };
      alignas(YMM_ALIGNMENT) Float mean[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float single[Float8::SIZE];
      store(profile.sampleRadii(Float8(xis)), mean);
      store(BurleyProfile::sampleRadii(profile.widths, Float8(xis)), single);
      for (auto sample = Zero<ASizeT>(); sample < Float8::SIZE; ++sample) {
        Assert::AreEqual(single[sample], mean[sample],
                         static_cast<Float>(1e-4) * single[sample] + static_cast<Float>(1e-5), L"the closed form",
                         LINE_INFO());
      }
    }

    TEST_METHOD(densityIsTheMeanOfTheProfiles) {
      alignas(YMM_ALIGNMENT) const Float paths[SpectralVector::SIZE] = {8, 7, 6, 5, 4, 3, 2, 1};
      const auto profile = BurleyProfile(SpectralVector(Half<Float>()), SpectralVector(paths));
      const auto r = static_cast<Float>(1.5);
      Assert::AreEqual(horizontalSum(profile.evaluate(r)) / static_cast<Float>(8), profile.density(r),
                       static_cast<Float>(1e-7), L"mean", LINE_INFO());
    }

    TEST_METHOD(sampledRadiiSpanTheCut) {
      const auto widths = Float8(Two<Float>());
      Assert::AreEqual(Zero<Float>(), x1(BurleyProfile::sampleRadii(widths, Zero<Float8>())),
                       static_cast<Float>(1e-5), L"xi 0 is the center", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(32), x1(BurleyProfile::sampleRadii(widths, One<Float8>())),
                       static_cast<Float>(0.05), L"xi 1 is the cut", LINE_INFO());
    }
  };
}
