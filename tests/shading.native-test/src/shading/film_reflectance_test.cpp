#include "shading_tests.h"

#include <cmath>
#include <complex>
#include <format>
#include <numbers>

namespace shading::test {
  TEST_CLASS(FilmReflectanceTest) {
    // Airy's sum over the passes through the film in double precision, by the complex amplitudes of its two sides (the
    // indices n0, n1 of the film and n2, the cosine in n0, thickness and wavelength in the same unit), for one
    // polarisation
    [[nodiscard]] static double airy(
        const double n0, const double n1, const double n2, const double cosine, const double thickness,
        const double wavelength, const bool parallel
    ) {
      using Complex = std::complex<double>;
      const auto sine = std::sqrt(1.0 - cosine * cosine);
      // the root whose wave decays into the film and beyond it
      const auto cosineIn = [&](const double n) {
        const auto root = std::sqrt(Complex(1.0 - (n0 * sine / n) * (n0 * sine / n), 0.0));
        return root.imag() < 0.0 ? -root : root;
      };
      const auto c0 = Complex(cosine);
      const auto c1 = cosineIn(n1);
      const auto c2 = cosineIn(n2);
      const auto amplitude = [&](const double from, const Complex &cosFrom, const double to, const Complex &cosTo) {
        const auto a = parallel ? to * cosFrom : from * cosFrom;
        const auto b = parallel ? from * cosTo : to * cosTo;
        return (a - b) / (a + b);
      };
      const auto r01 = amplitude(n0, c0, n1, c1);
      const auto r12 = amplitude(n1, c1, n2, c2);
      const auto passes = std::exp(Complex(0.0, 4.0 * std::numbers::pi * n1 * thickness / wavelength) * c1);
      return std::norm((r01 + r12 * passes) / (1.0 + r01 * r12 * passes));
    }

    [[nodiscard]] static double unpolarized(
        const double n0, const double n1, const double n2, const double cosine, const double thickness,
        const double wavelength
    ) {
      return 0.5 * (airy(n0, n1, n2, cosine, thickness, wavelength, false)
                    + airy(n0, n1, n2, cosine, thickness, wavelength, true));
    }

    // filmReflectance for the indices and the thickness (nm), at 8 cosines or wavelengths (nm)
    [[nodiscard]] static Float8 film(
        const double n0, const double n1, const double n2, const Float8 &cosines, const double thickness,
        const Float8 &wavelengths
    ) {
      return filmReflectance(
          cosines, Float8(static_cast<Float>(n0 / n2)), Float8(static_cast<Float>(n2 / n0)),
          Float8(static_cast<Float>(n1 / n0 * n1 / n0)),
          Float8(static_cast<Float>(4.0 * std::numbers::pi * n0 * thickness)) / wavelengths
      );
    }

    [[nodiscard]] static Float8 visibleWavelengths() {
      return Float8(400, 450, 500, 550, 600, 650, 700, 750);
    }

  public:
    TEST_METHOD(isAirysSumAtEveryThicknessAngleAndWavelength) {
      // a soap film, oil on water, a coating on glass, a dense film, and each from the other side, with angles beyond
      // the critical ones; the last a film less dense than both sides, through which light tunnels
      constexpr double stacks[][3] = {
          {1.0, 1.33, 1.0}, {1.0, 1.5, 1.33}, {1.33, 1.5, 1.0}, {1.0, 1.38, 1.52}, {1.52, 1.38, 1.0},
          {1.0, 2.3, 1.5}, {1.5, 1.0, 1.5}, {1.5, 1.2, 1.8}
      };
      const auto wavelengths = visibleWavelengths();
      for (const auto &[n0, n1, n2] : stacks) {
        for (auto thickness = 0.0; thickness <= 2000.0; thickness += 37.0) {
          for (const auto cosine : {1.0, 0.93, 0.8, 0.71, 0.55, 0.3, 0.05}) {
            const auto actual = film(n0, n1, n2, Float8(static_cast<Float>(cosine)), thickness, wavelengths);
            const auto passes = n0 / n2 * std::sqrt(1.0 - cosine * cosine) < 1.0;
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
              const auto expected =
                  passes ? unpolarized(n0, n1, n2, cosine, thickness, static_cast<double>(wavelengths[lane])) : 1.0;
              Assert::AreEqual(
                  expected, static_cast<double>(actual[lane]), 2e-4,
                  std::format(
                      L"{} {} {} at {} nm, cosine {}, {} nm", n0, n1, n2, thickness, cosine,
                      static_cast<double>(wavelengths[lane])
                  ).c_str(), LINE_INFO()
              );
            }
          }
        }
      }
    }

    TEST_METHOD(ofNoThicknessIsTheBareInterface) {
      const auto cosines = Float8(
          static_cast<Float>(-0.2), Zero<Float>(), static_cast<Float>(0.01), static_cast<Float>(0.3), Half<Float>(),
          static_cast<Float>(0.8), One<Float>(), static_cast<Float>(1.3)
      );
      constexpr double interfaces[][2] = {{1.0, 1.5}, {1.5, 1.0}, {1.0, 1.0}, {1.33, 1.5}};
      for (const auto &[n0, n2] : interfaces) {
        const auto bare = fresnelReflectance(
            cosines, Float8(static_cast<Float>(n0 / n2)), Float8(static_cast<Float>(n2 / n0))
        );
        const auto uncovered = film(n0, 1.4, n2, cosines, 0.0, visibleWavelengths());
        // nor does a film of the index of one of the media show
        const auto unseen = film(n0, n0, n2, cosines, 300.0, visibleWavelengths());
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
          Assert::AreEqual(bare[lane], uncovered[lane], static_cast<Float>(1e-6), L"no film", LINE_INFO());
          // (at a grazing angle in a medium of the film's index the terms are at their limits)
          if (cosines[lane] > static_cast<Float>(0.005)) {
            Assert::AreEqual(bare[lane], unseen[lane], static_cast<Float>(1e-4), L"the medium's index", LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(aQuarterWaveOfTheMeanIndexReflectsNothingAtItsWavelength) {
      // an antireflective coating: index sqrt(n2), a quarter of 550 nm thick; half a wave shows the bare glass
      const auto index = std::sqrt(1.5);
      const auto quarter = film(1.0, index, 1.5, One<Float8>(), 550.0 / 4.0 / index, visibleWavelengths());
      Assert::AreEqual(Zero<Float>(), quarter[3], static_cast<Float>(1e-6), L"550 nm", LINE_INFO());
      Assert::IsTrue(quarter[0] > static_cast<Float>(0.005), L"400 nm", LINE_INFO());
      Assert::IsTrue(quarter[7] > static_cast<Float>(0.004), L"750 nm", LINE_INFO());
      const auto half = film(1.0, index, 1.5, One<Float8>(), 550.0 / 2.0 / index, visibleWavelengths());
      Assert::AreEqual(static_cast<Float>(0.04), half[3], static_cast<Float>(1e-5), L"half a wave", LINE_INFO());
    }

    TEST_METHOD(reflectsTheSameFromBothSides) {
      // a ray's two directions at a film of oil on water: what one side doesn't get back the other transmits alike
      const auto cosines = Float8(
          static_cast<Float>(0.05), static_cast<Float>(0.2), static_cast<Float>(0.35), static_cast<Float>(0.5),
          static_cast<Float>(0.6), static_cast<Float>(0.75), static_cast<Float>(0.9), One<Float>()
      );
      const auto ratio = Float8(static_cast<Float>(1.0 / 1.33));
      const auto refracted = vectorization::sqrt(One<Float8>() - sqr(ratio) * (One<Float8>() - sqr(cosines)));
      const auto above = film(1.0, 1.5, 1.33, cosines, 420.0, visibleWavelengths());
      const auto below = film(1.33, 1.5, 1.0, refracted, 420.0, visibleWavelengths());
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
        Assert::AreEqual(above[lane], below[lane], static_cast<Float>(1e-4), L"both sides", LINE_INFO());
      }
    }
  };
}
