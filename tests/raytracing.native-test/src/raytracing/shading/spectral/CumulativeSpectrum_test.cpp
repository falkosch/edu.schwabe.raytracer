#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>
#include <raytracing/shading/spectral/WavelengthRange.h>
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
        // the strata's centres, each context's wavelengths the spectrum's means over the tents of the half-width
        [[nodiscard]] Float4 contextsXYZ(const CumulativeSpectrum& spectrum, const ASizeT strata, const Float halfWidth)
        {
            const auto stratumWidth = DELTA_LAMBDA / static_cast<Float>(strata);
            auto sum = Zero<Float4>();
            for (auto stratum = Zero<ASizeT>(); stratum < strata; ++stratum)
            {
                const auto hero = LAMBDA_MIN + (static_cast<Float>(stratum) + Half<Float>()) * stratumWidth;
                const auto wavelengths = wavelengthsAt(hero);
                sum += spectrumToXYZ(Spectrum{spectrum.meanAt(wavelengths, halfWidth)}, makeXYZContext(hero));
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

        // The spectrum's integral over the visible range
        [[nodiscard]] Float visiblePower(const CumulativeSpectrum& spectrum) noexcept
        {
            constexpr auto Step = CumulativeSpectrum::Step;
            constexpr auto Lower = static_cast<ASizeT>((LAMBDA_MIN - CumulativeSpectrum::First) / Step);
            constexpr auto Upper = static_cast<ASizeT>((LAMBDA_MAX - CumulativeSpectrum::First) / Step);
            return spectrum.integral[Upper] - spectrum.integral[Lower];
        }
    }

    TEST_CLASS(CumulativeSpectrumTest)
    {
    public:
        // A line's light lies within any tent around it: its mean is its power per the half-width at the tent's peak,
        // less by the distance from it, 0 beyond it; two tents of a half-width apart share it. (The line lies on a grid
        // point, so that it spreads over the two steps around it: at the peak, a quarter nm per the half-width less.)
        TEST_METHOD(aLinesTentMeanIsItsPowerByTheDistance)
        {
            const std::array lines{SpectralLine{static_cast<Float>(550), One<Float>()}};
            const auto spectrum = CumulativeSpectrum::ofLines(lines);
            const auto power = visiblePower(spectrum);
            const auto at = wavelengthsAt(static_cast<Float>(550));
            for (const auto halfWidth : {static_cast<Float>(5), static_cast<Float>(20)})
            {
                Assert::AreEqual(
                    power * (One<Float>() - static_cast<Float>(0.25) / halfWidth),
                    x1(spectrum.meanAt(at, halfWidth)) * halfWidth, static_cast<Float>(1e-3) * power, L"its peak",
                    LINE_INFO()
                );
            }
            Assert::AreEqual(
                static_cast<Float>(0.75) * power,
                x1(spectrum.meanAt(wavelengthsAt(static_cast<Float>(545)), static_cast<Float>(20)))
                    * static_cast<Float>(20),
                static_cast<Float>(1e-3) * power, L"a quarter of the half-width away", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), x2(spectrum.meanAt(at, static_cast<Float>(20))), static_cast<Float>(1e-6) * power,
                L"none at 600 nm", LINE_INFO()
            );
            // halfway between two of a context's wavelengths, tents of their distance
            const auto between = spectrum.meanAt(wavelengthsAt(static_cast<Float>(525)), static_cast<Float>(50));
            Assert::AreEqual(
                power, (x1(between) + x2(between)) * static_cast<Float>(50), static_cast<Float>(1e-3) * power,
                L"shared", LINE_INFO()
            );
        }

        // The tents of a preview's pixel contexts (8 strata of a step, each wavelength's tent two strata wide to either
        // side) cover the visible range: over all of them, a line at either end has its whole power as one in the
        // middle, a line beyond the range none; an even table is 1 at every wavelength, at the ends too (the spectrum
        // mirrored there)
        TEST_METHOD(aPixelsTentsCoverTheVisibleRange)
        {
            constexpr ASizeT Strata = 8;
            const auto spacing = DELTA_LAMBDA / static_cast<Float>(Strata);
            const auto halfWidth = Two<Float>() * spacing;
            // the sum of the means over the contexts' wavelengths, per a stratum
            const auto covered = [&](const CumulativeSpectrum& spectrum)
            {
                auto sum = Zero<Float8>();
                for (auto stratum = Zero<ASizeT>(); stratum < Strata; ++stratum)
                {
                    const auto hero = LAMBDA_MIN + (static_cast<Float>(stratum) + Half<Float>()) * spacing;
                    sum += spectrum.meanAt(wavelengthsAt(hero), halfWidth);
                }
                return horizontalSum(sum) * spacing;
            };
            for (const auto wavelength : {static_cast<Float>(381), static_cast<Float>(600), static_cast<Float>(779)})
            {
                const std::array line{SpectralLine{wavelength, One<Float>()}};
                const auto spectrum = CumulativeSpectrum::ofLines(line);
                const auto power = visiblePower(spectrum);
                Assert::AreEqual(power, covered(spectrum), static_cast<Float>(2e-3) * power, L"all of it", LINE_INFO());
            }
            const std::array outside{
                SpectralLine{static_cast<Float>(375), One<Float>()}, SpectralLine{static_cast<Float>(600), One<Float>()},
                SpectralLine{static_cast<Float>(790), One<Float>()}
            };
            const auto beyond = CumulativeSpectrum::ofLines(outside);
            Assert::AreEqual(
                visiblePower(beyond), covered(beyond), static_cast<Float>(2e-3) * visiblePower(beyond),
                L"the line within the range only", LINE_INFO()
            );
            std::array<Float, 81> values{};
            values.fill(static_cast<Float>(7));
            const auto even = CumulativeSpectrum::ofTable(LAMBDA_MIN, static_cast<Float>(5), values);
            for (auto stratum = Zero<ASizeT>(); stratum < Strata; ++stratum)
            {
                const auto hero = LAMBDA_MIN + (static_cast<Float>(stratum) + Half<Float>()) * spacing;
                const auto ones = even.meanAt(wavelengthsAt(hero), halfWidth);
                for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
                {
                    Assert::AreEqual(One<Float>(), ones[lane], static_cast<Float>(1e-3), L"1", LINE_INFO());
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

        // An even table is 1 everywhere at luminance 1, also where a tent reaches over the range's ends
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
            const auto ends = spectrum.meanAt(wavelengthsAt(static_cast<Float>(381)), static_cast<Float>(12));
            Assert::AreEqual(One<Float>(), x1(ends), static_cast<Float>(1e-3), L"at the lower end", LINE_INFO());
            const auto upper = spectrum.meanAt(Float8(static_cast<Float>(779)), static_cast<Float>(12));
            Assert::AreEqual(One<Float>(), x1(upper), static_cast<Float>(1e-3), L"at the upper end", LINE_INFO());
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

        // A band that isn't visible, an infrared illuminator's: nothing of it within the visible range, not even of its
        // flank, and the power of a flat spectrum of 1 over that range, at any width. Its half width is as a visible
        // one's
        TEST_METHOD(aBandBeyondTheVisibleIsInvisible)
        {
            const WavelengthRange infrared{static_cast<Float>(700), static_cast<Float>(400)};
            for (const auto width : {Zero<Float>(), static_cast<Float>(40), static_cast<Float>(200)})
            {
                const auto band = CumulativeSpectrum::narrowBand(static_cast<Float>(850), width);
                Assert::IsTrue(allTrue(band.xyz() == Zero<Float4>()), L"no colour", LINE_INFO());
                for (const auto hero : {static_cast<Float>(383), static_cast<Float>(429.5)})
                {
                    const auto seen = band.meanAt(wavelengthsAt(hero), static_cast<Float>(12.5));
                    Assert::IsTrue(allTrue(seen == Zero<Float8>()), L"nothing visible", LINE_INFO());
                }
                Assert::AreEqual(Zero<Float>(), visiblePower(band), L"no visible power", LINE_INFO());
                Assert::AreEqual(
                    LAMBDA_RANGE, band.integral.back() - band.integral.front(), static_cast<Float>(0.05), L"its power",
                    LINE_INFO()
                );
            }
            const auto band = CumulativeSpectrum::narrowBand(static_cast<Float>(850), static_cast<Float>(40));
            const auto at = [&](const int wavelength)
            {
                return x1(band.meanAt(Float8(static_cast<Float>(wavelength)), One<Float>(), infrared));
            };
            Assert::AreEqual(Half<Float>(), at(830) / at(850), static_cast<Float>(5e-3), L"below", LINE_INFO());
            Assert::AreEqual(Half<Float>(), at(870) / at(850), static_cast<Float>(5e-3), L"above", LINE_INFO());
        }

        // The tents of a sensor's contexts cover its range as those of the observer's do the visible: a line within it
        // has its whole power, one beyond it none, and an even table is even up to the ends
        TEST_METHOD(aSensorsTentsCoverItsRange)
        {
            constexpr ASizeT Strata = 8;
            const WavelengthRange range{static_cast<Float>(700), static_cast<Float>(400)};
            const auto spacing = range.step() / static_cast<Float>(Strata);
            const auto covered = [&](const CumulativeSpectrum& spectrum)
            {
                auto sum = Zero<Float8>();
                for (auto stratum = Zero<ASizeT>(); stratum < Strata; ++stratum)
                {
                    const auto hero = range.first + (static_cast<Float>(stratum) + Half<Float>()) * spacing;
                    sum += spectrum.meanAt(wavelengthsAt(hero, range), Two<Float>() * spacing, range);
                }
                return horizontalSum(sum) * spacing;
            };
            for (const auto wavelength : {701, 850, 1099})
            {
                const auto line = CumulativeSpectrum::narrowBand(static_cast<Float>(wavelength), Zero<Float>());
                const auto power = line.integral.back() - line.integral.front();
                Assert::AreEqual(power, covered(line), static_cast<Float>(2e-3) * power, L"all of it", LINE_INFO());
            }
            const auto beyond = CumulativeSpectrum::narrowBand(static_cast<Float>(690), Zero<Float>());
            Assert::AreEqual(Zero<Float>(), covered(beyond), static_cast<Float>(1e-3), L"none of it", LINE_INFO());

            const auto even =
                CumulativeSpectrum::measured(static_cast<Float>(500), Zero<Float>(), floatArray({0.7}));
            for (const auto hero : {static_cast<Float>(700.5), static_cast<Float>(725), static_cast<Float>(749.5)})
            {
                const auto means = even.meanAt(wavelengthsAt(hero, range), static_cast<Float>(12.5), range);
                for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
                {
                    Assert::AreEqual(
                        static_cast<Float>(0.7), means[lane], static_cast<Float>(1e-4), L"even", LINE_INFO()
                    );
                }
            }
        }

        // The visible range's means by the general way are those of the observer's within rounding
        TEST_METHOD(bothWaysToTheMeansAgree)
        {
            const auto band = CumulativeSpectrum::narrowBand(static_cast<Float>(530), static_cast<Float>(20));
            // (a range that isn't the visible one but by its width's last digits)
            const WavelengthRange nearlyVisible{LAMBDA_MIN, LAMBDA_RANGE + static_cast<Float>(1e-3)};
            for (const auto hero : {static_cast<Float>(381), static_cast<Float>(405), static_cast<Float>(429)})
            {
                const auto visible = band.meanAt(wavelengthsAt(hero), static_cast<Float>(12.5));
                const auto general = band.meanAt(wavelengthsAt(hero), static_cast<Float>(12.5), nearlyVisible);
                Assert::IsTrue(
                    allTrue(abs(visible - general) < Float8(static_cast<Float>(2e-3))), L"the same", LINE_INFO()
                );
            }
        }

        // A measured table keeps its values: linear between them, held beyond them, not scaled to a luminance; a
        // single value everywhere
        TEST_METHOD(aMeasuredTableIsKeptAsItIs)
        {
            const auto values = floatArray({0.2, 0.6, 1.0, 0.4});
            const auto table = CumulativeSpectrum::measured(static_cast<Float>(400), static_cast<Float>(100), values);
            // 425, 475, ..., 775 nm: between the values (at a kink, the tent's mean is below it)
            const auto means = table.meanAt(wavelengthsAt(static_cast<Float>(425)), One<Float>());
            const auto expected = floatArray({0.3, 0.5, 0.7, 0.9, 0.85, 0.55, 0.4, 0.4});
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(expected[lane], means[lane], static_cast<Float>(1e-3), L"the table", LINE_INFO());
            }
            const auto before = table.meanAt(wavelengthsAt(static_cast<Float>(382)), static_cast<Float>(6));
            Assert::AreEqual(
                static_cast<Float>(0.2), x1(before), static_cast<Float>(1e-3), L"held before its values", LINE_INFO()
            );

            const auto single =
                CumulativeSpectrum::measured(static_cast<Float>(500), Zero<Float>(), floatArray({0.7}));
            const auto everywhere = single.meanAt(wavelengthsAt(static_cast<Float>(437)), static_cast<Float>(6.25));
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(
                    static_cast<Float>(0.7), everywhere[lane], static_cast<Float>(1e-3), L"one value", LINE_INFO()
                );
            }
        }

        // A green LED is a saturated green, as bright as a blue one
        TEST_METHOD(aGreenLEDIsSaturated)
        {
            const auto green = CumulativeSpectrum::narrowBand(static_cast<Float>(530), static_cast<Float>(20)).xyz();
            Assert::IsTrue(chromaticityY(green) > static_cast<Float>(0.7), L"green", LINE_INFO());
            Assert::IsTrue(chromaticityX(green) < static_cast<Float>(0.25), L"saturated", LINE_INFO());
        }

        // A line's colour and brightness over a full render's contexts (9 sub-samples, each wavelength's tent two
        // strata of 5.56 nm wide to either side) and over a preview's (8 pixel contexts of one sub-sample, 6.25 nm) are
        // those of its exact integral (the laser's xy 0.1702, 0.7965, Y 1; the sodium D lines' 0.5698, 0.4284; the
        // item's tools in Python, 1 nm CMFs) to the tents' second order: the laser's x +0.003 and y -0.004, Y 0.986
        // (the preview's +0.004, -0.005, 0.984), sodium's within 0.002. Boxes of three strata had the laser at +0.008
        // and -0.007, the preview's 50 nm boxes at +0.013, -0.038 and Y 0.909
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
                    {&laser, 9, Two<Float>() * DELTA_LAMBDA / static_cast<Float>(9), 0.1702, 0.7965, 1, 0.006,
                     L"laser, full render"},
                    {&sodium, 9, Two<Float>() * DELTA_LAMBDA / static_cast<Float>(9), 0.5698, 0.4284, 1, 0.003,
                     L"sodium, full render"},
                    {&laser, 8, Two<Float>() * DELTA_LAMBDA / static_cast<Float>(8), 0.1702, 0.7965, 1, 0.006,
                     L"laser, preview"},
                    {&sodium, 8, Two<Float>() * DELTA_LAMBDA / static_cast<Float>(8), 0.5698, 0.4284, 1, 0.003,
                     L"sodium, preview"},
                };
            for (const auto& [spectrum, strata, halfWidth, expectedX, expectedY, luminance, tolerance, name] : cases)
            {
                const auto xyz = contextsXYZ(*spectrum, strata, halfWidth);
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
