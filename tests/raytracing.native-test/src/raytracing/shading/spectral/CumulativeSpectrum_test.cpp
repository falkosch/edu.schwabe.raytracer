#include "raytracing_tests.h"

#include <raytracing/shading/spectral/CumulativeSpectrum.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/spectrum.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vectorization.h>

#include <array>
#include <tuple>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    namespace
    {
        // The chromaticity and luminance the raytracer averages over its contexts: strata heroes a stratum apart at
        // the strata's centres, each context's wavelengths the spectrum's means over the width
        [[nodiscard]] Float4 contextsXYZ(const CumulativeSpectrum& spectrum, const ASizeT strata, const Float width)
        {
            const auto stratumWidth = DELTA_LAMBDA / static_cast<Float>(strata);
            auto sum = Zero<Float4>();
            for (auto stratum = Zero<ASizeT>(); stratum < strata; ++stratum)
            {
                const auto hero = LAMBDA_MIN + (static_cast<Float>(stratum) + Half<Float>()) * stratumWidth;
                const auto wavelengths = wavelengthsAt(hero);
                sum += spectrumToXYZ(Spectrum{spectrum.meanAt(wavelengths, width)}, makeXYZContext(hero));
            }
            return sum / Float4(static_cast<Float>(strata));
        }

        [[nodiscard]] Float chromaticityX(const Float4& xyz) noexcept
        {
            return x(xyz) / (x(xyz) + y(xyz) + z(xyz));
        }

        [[nodiscard]] Float chromaticityY(const Float4& xyz) noexcept
        {
            return y(xyz) / (x(xyz) + y(xyz) + z(xyz));
        }
    }

    TEST_CLASS(CumulativeSpectrumTest)
    {
    public:
        // A line's light lies within any band around it: its mean is its power per the band's width, 0 off it
        TEST_METHOD(aLinesMeanIsItsPowerPerTheWidth)
        {
            const std::array lines{SpectralLine{static_cast<Float>(550), One<Float>()}};
            const auto spectrum = CumulativeSpectrum::ofLines(lines);
            const auto at = wavelengthsAt(static_cast<Float>(550));
            const auto narrow = x1(spectrum.meanAt(at, static_cast<Float>(5)));
            const auto wide = x1(spectrum.meanAt(at, static_cast<Float>(20)));
            Assert::IsTrue(narrow > Zero<Float>(), L"lit", LINE_INFO());
            Assert::AreEqual(
                narrow * static_cast<Float>(5), wide * static_cast<Float>(20), static_cast<Float>(1e-4) * narrow,
                L"the same power", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), x2(spectrum.meanAt(at, static_cast<Float>(20))), L"none at 600 nm", LINE_INFO()
            );
            // halfway between the bands of two contexts' wavelengths
            const auto between = wavelengthsAt(static_cast<Float>(525));
            Assert::AreEqual(
                narrow * static_cast<Float>(5),
                (x1(spectrum.meanAt(between, static_cast<Float>(50)))
                 + x2(spectrum.meanAt(between, static_cast<Float>(50))))
                    * static_cast<Float>(50),
                static_cast<Float>(1e-4) * narrow, L"in one band", LINE_INFO()
            );
        }

        // A preview pixel's bands (its context's 8 wavelengths, each over 50 nm) tile the visible range: a line near
        // either end lies in the first or the last band, of the width that reaches the end, a line beyond the range in
        // none; an even table is 1 in the end bands too
        TEST_METHOD(aPixelsBandsTileTheVisibleRange)
        {
            const std::array lines{
                SpectralLine{static_cast<Float>(381), One<Float>()}, SpectralLine{static_cast<Float>(600), One<Float>()},
                SpectralLine{static_cast<Float>(779), One<Float>()}
            };
            const std::array outside{
                SpectralLine{static_cast<Float>(375), One<Float>()}, SpectralLine{static_cast<Float>(600), One<Float>()},
                SpectralLine{static_cast<Float>(790), One<Float>()}
            };
            std::array<Float, 81> values{};
            values.fill(static_cast<Float>(7));
            const auto spectrum = CumulativeSpectrum::ofLines(lines);
            const auto beyond = CumulativeSpectrum::ofLines(outside);
            const auto even = CumulativeSpectrum::ofTable(LAMBDA_MIN, static_cast<Float>(5), values);
            const auto width = static_cast<Float>(50);
            for (auto stratum = Zero<ASizeT>(); stratum < 8; ++stratum)
            {
                // the pixel contexts of a preview's sub-sample
                const auto hero = LAMBDA_MIN + (static_cast<Float>(stratum) + Half<Float>()) * width / static_cast<Float>(8);
                const auto means = spectrum.meanAt(wavelengthsAt(hero), width);
                auto interior = Zero<Float>();
                for (auto lane = One<ASizeT>(); lane < 7; ++lane)
                {
                    interior += means[lane] * width;
                }
                Assert::IsTrue(interior > Zero<Float>(), L"the line at 600 nm", LINE_INFO());
                Assert::AreEqual(
                    interior, means[0] * (hero + Half<Float>() * width - LAMBDA_MIN),
                    static_cast<Float>(1e-4) * interior, L"the first band's line", LINE_INFO()
                );
                Assert::AreEqual(
                    interior, means[7] * (LAMBDA_MAX - (hero + static_cast<Float>(325))),
                    static_cast<Float>(1e-4) * interior, L"the last band's line", LINE_INFO()
                );
                const auto none = beyond.meanAt(wavelengthsAt(hero), width);
                Assert::AreEqual(Zero<Float>(), none[0], L"none below 380 nm", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), none[7], L"none beyond 780 nm", LINE_INFO());
                const auto ones = even.meanAt(wavelengthsAt(hero), width);
                for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
                {
                    Assert::AreEqual(One<Float>(), ones[lane], static_cast<Float>(1e-4), L"1", LINE_INFO());
                }
            }
        }

        // The factories scale to luminance 1, as the raytracer's Y has it (per the integral of y-bar)
        TEST_METHOD(theFactoriesScaleToLuminanceOne)
        {
            const std::array lines{
                SpectralLine{static_cast<Float>(450), One<Float>()}, SpectralLine{static_cast<Float>(610), Two<Float>()}
            };
            const std::array values{One<Float>(), One<Float>(), One<Float>()};
            for (const auto& spectrum :
                 {CumulativeSpectrum::ofLines(lines),
                  CumulativeSpectrum::narrowBand(static_cast<Float>(530), static_cast<Float>(20)),
                  CumulativeSpectrum::narrowBand(static_cast<Float>(450), Zero<Float>()),
                  CumulativeSpectrum::ofTable(static_cast<Float>(380), static_cast<Float>(200), values)})
            {
                Assert::AreEqual(One<Float>(), y(spectrum.xyz()), static_cast<Float>(1e-4), L"Y", LINE_INFO());
            }
        }

        // An even table is 1 everywhere at luminance 1, and 0 beyond its ends
        TEST_METHOD(anEvenTableIsOneWithinItsEnds)
        {
            std::array<Float, 81> values{};
            values.fill(static_cast<Float>(7));
            const auto spectrum = CumulativeSpectrum::ofTable(static_cast<Float>(380), static_cast<Float>(5), values);
            const auto means = spectrum.meanAt(wavelengthsAt(static_cast<Float>(400)), One<Float>());
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(One<Float>(), means[lane], static_cast<Float>(1e-4), L"1", LINE_INFO());
            }
            // (wavelengthsAt would wrap these into the visible range)
            Assert::AreEqual(
                Zero<Float>(), x1(spectrum.meanAt(Float8(static_cast<Float>(790)), Two<Float>())),
                L"none beyond 780 nm", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), x1(spectrum.meanAt(Float8(static_cast<Float>(370)), Two<Float>())), L"none below 380 nm",
                LINE_INFO()
            );
        }

        // A narrow band is half its peak at half its width from it; of width 0 it is a line
        TEST_METHOD(aNarrowBandIsHalfItsPeakAtHalfItsWidth)
        {
            const auto band = CumulativeSpectrum::narrowBand(static_cast<Float>(530), static_cast<Float>(20));
            const auto peak = x1(band.meanAt(wavelengthsAt(static_cast<Float>(530)), One<Float>()));
            const auto below = x1(band.meanAt(wavelengthsAt(static_cast<Float>(520)), One<Float>()));
            const auto above = x1(band.meanAt(wavelengthsAt(static_cast<Float>(540)), One<Float>()));
            Assert::AreEqual(Half<Float>(), below / peak, static_cast<Float>(5e-3), L"below", LINE_INFO());
            Assert::AreEqual(Half<Float>(), above / peak, static_cast<Float>(5e-3), L"above", LINE_INFO());

            const std::array lines{SpectralLine{static_cast<Float>(532), One<Float>()}};
            const auto line = CumulativeSpectrum::ofLines(lines);
            const auto laser = CumulativeSpectrum::narrowBand(static_cast<Float>(532), Zero<Float>());
            const auto at = wavelengthsAt(static_cast<Float>(531));
            Assert::AreEqual(
                x1(line.meanAt(at, static_cast<Float>(6))), x1(laser.meanAt(at, static_cast<Float>(6))),
                static_cast<Float>(1e-4) * x1(line.meanAt(at, static_cast<Float>(6))), L"a line", LINE_INFO()
            );
        }

        // A green LED is a saturated green, as bright as a blue one
        TEST_METHOD(aGreenLEDIsSaturated)
        {
            const auto green = CumulativeSpectrum::narrowBand(static_cast<Float>(530), static_cast<Float>(20)).xyz();
            Assert::IsTrue(chromaticityY(green) > static_cast<Float>(0.7), L"green", LINE_INFO());
            Assert::IsTrue(chromaticityX(green) < static_cast<Float>(0.25), L"saturated", LINE_INFO());
        }

        // A line's colour and brightness over a full render's contexts (9 sub-samples, each wavelength the mean over
        // its stratum of 5.56 nm) are those of its exact integral (the laser's xy 0.1702, 0.7965, Y 1; the sodium D
        // lines' 0.5698, 0.4284), over a preview's (8 pixel contexts of one sub-sample, each wavelength the mean over
        // the sub-sample's 50 nm, so that every pixel sees the line) a little off: the laser's 0.1833, 0.7583, Y 0.909,
        // sodium's 0.5531, 0.4451, Y 0.988 (the item's tools in Python, 1 nm CMFs)
        TEST_METHOD(aLinesColourOverTheContextsIsItsOwn)
        {
            const auto laser = CumulativeSpectrum::narrowBand(static_cast<Float>(532), Zero<Float>());
            const std::array sodiumLines{
                SpectralLine{static_cast<Float>(588.995), Two<Float>()},
                SpectralLine{static_cast<Float>(589.592), One<Float>()}
            };
            const auto sodium = CumulativeSpectrum::ofLines(sodiumLines);
            const std::tuple<const CumulativeSpectrum*, ASizeT, Float, double, double, double, double, const wchar_t*>
                cases[]{
                    {&laser, 9, DELTA_LAMBDA / static_cast<Float>(9), 0.1702, 0.7965, 1, 0.01, L"laser, full render"},
                    {&sodium, 9, DELTA_LAMBDA / static_cast<Float>(9), 0.5698, 0.4284, 1, 0.01, L"sodium, full render"},
                    {&laser, 8, DELTA_LAMBDA, 0.1833, 0.7583, 0.909, 0.005, L"laser, preview"},
                    {&sodium, 8, DELTA_LAMBDA, 0.5531, 0.4451, 0.988, 0.005, L"sodium, preview"},
                };
            for (const auto& [spectrum, strata, width, expectedX, expectedY, luminance, tolerance, name] : cases)
            {
                const auto xyz = contextsXYZ(*spectrum, strata, width);
                Assert::AreEqual(
                    static_cast<Float>(expectedX), chromaticityX(xyz), static_cast<Float>(tolerance), name, LINE_INFO()
                );
                Assert::AreEqual(
                    static_cast<Float>(expectedY), chromaticityY(xyz), static_cast<Float>(tolerance), name, LINE_INFO()
                );
                Assert::AreEqual(static_cast<Float>(luminance), y(xyz), static_cast<Float>(0.02), name, LINE_INFO());
            }
        }
    };
}
