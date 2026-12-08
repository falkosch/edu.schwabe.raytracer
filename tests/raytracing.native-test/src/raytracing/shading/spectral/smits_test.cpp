#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include "raytracing/shading/color/primaries.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/illuminants.h"
#include "raytracing/shading/spectral/smits.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (SmitsTest)
    {
        public
        :
        TEST_METHOD(whiteProducesNearUniformSpectrum)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto s = rgbToSpectrum(zeroW(One<Float4>()), w);
            const Float vals[] = {x1(s), x2(s), x3(s), x4(s), x5(s), x6(s), x7(s), x8(s)};
            for (const auto lane : vals)
            {
                Assert::AreEqual(
                    One<Float>(), lane, static_cast<Float>(0.1), L"white spectrum near 1.0", LINE_INFO()
                );
            }
        }

        TEST_METHOD(basisOverloadMatchesWavelengthOverload)
        {
            const auto w = wavelengthsAt(static_cast<Float>(437));
            const auto basis = smitsBasisAt(w);
            const Float4 colors[] = {
                Float4{static_cast<Float>(0.2), Half<Float>(), static_cast<Float>(0.9), Zero<Float>()},
                Float4{static_cast<Float>(0.9), static_cast<Float>(0.1), static_cast<Float>(0.4), Zero<Float>()},
                Float4{static_cast<Float>(0.3), static_cast<Float>(0.8), static_cast<Float>(0.1), Zero<Float>()}
            };
            for (const auto& rgb : colors)
            {
                const auto fromBasis = rgbToSpectrum(rgb, basis);
                const auto fromWavelengths = rgbToSpectrum(rgb, w);
                const Float a[] = {
                    x1(fromBasis), x2(fromBasis), x3(fromBasis), x4(fromBasis),
                    x5(fromBasis), x6(fromBasis), x7(fromBasis), x8(fromBasis)
                };
                const Float b[] = {
                    x1(fromWavelengths), x2(fromWavelengths), x3(fromWavelengths), x4(fromWavelengths),
                    x5(fromWavelengths), x6(fromWavelengths), x7(fromWavelengths), x8(fromWavelengths)
                };
                for (ASizeT i = 0; i < SPECTRAL_SAMPLES; ++i)
                {
                    // Same arithmetic along two call paths; allow for differently contracted or folded FMAs.
                    Assert::AreEqual(
                        b[i], a[i], static_cast<Float>(1e-6), L"same spectrum from precomputed basis", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(wavelengthsBeyondBasisRangeUseLastSample)
        {
            // The basis spectra end at 720nm: lane 8 of hero 380 (730nm) and lane 7 of hero 420 (720nm) agree.
            const auto beyond = rgbToSpectrum(
                Float4{One<Float>(), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>()},
                wavelengthsAt(static_cast<Float>(380))
            );
            const auto atEnd = rgbToSpectrum(
                Float4{One<Float>(), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>()},
                wavelengthsAt(static_cast<Float>(420))
            );
            Assert::AreEqual(
                x7(atEnd), x8(beyond), static_cast<Float>(1e-6), L"clamped to the last basis sample", LINE_INFO()
            );
        }

        TEST_METHOD(everyOrderOfTheChannelsWeighsItsOwnSpectra)
        {
            // Smits: white by the least channel, the secondary colour opposite it by the middle one's distance from
            // it, the greatest one's primary by its distance from the middle one; also where two channels are equal
            const auto basis = smitsBasisAt(wavelengthsAt(static_cast<Float>(380)));
            const Float8 SmitsBasis::* const secondaries[] = {
                &SmitsBasis::cyan, &SmitsBasis::magenta, &SmitsBasis::yellow
            };
            const Float8 SmitsBasis::* const primaries[] = {&SmitsBasis::red, &SmitsBasis::green, &SmitsBasis::blue};
            const auto low = static_cast<Float>(0.2);
            const auto mid = static_cast<Float>(0.5);
            const auto high = static_cast<Float>(0.9);
            for (const auto& levels : {std::array{low, mid, high}, std::array{low, low, high},
                                       std::array{low, high, high}})
            {
                for (ASizeT least = 0; least < 3; ++least)
                {
                    for (ASizeT greatest = 0; greatest < 3; ++greatest)
                    {
                        if (greatest == least)
                        {
                            continue;
                        }
                        auto rgb = Zero<Float4>();
                        rgb[least] = levels[0];
                        rgb[3 - least - greatest] = levels[1];
                        rgb[greatest] = levels[2];
                        const auto expected = max(
                            Zero<Float8>(),
                            multiplyAdd(
                                Float8(levels[2] - levels[1]), basis.*primaries[greatest],
                                multiplyAdd(
                                    Float8(levels[1] - levels[0]), basis.*secondaries[least],
                                    Float8(levels[0]) * basis.white
                                )
                            )
                        );
                        const auto actual = rgbToSpectrum(rgb, basis);
                        for (ASizeT lane = 0; lane < Float8::SIZE; ++lane)
                        {
                            Assert::AreEqual(expected[lane], actual[lane], L"the order's spectra", LINE_INFO());
                        }
                    }
                }
            }
        }

        TEST_METHOD(blackProducesZeroSpectrum)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto s = rgbToSpectrum(Zero<Float4>(), w);
            const Float vals[] = {x1(s), x2(s), x3(s), x4(s), x5(s), x6(s), x7(s), x8(s)};
            for (const auto lane : vals)
            {
                Assert::AreEqual(
                    Zero<Float>(), lane, static_cast<Float>(1e-6), L"black spectrum is zero", LINE_INFO()
                );
            }
        }

        TEST_METHOD(primaryRedHighInRedRegion)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto s = rgbToSpectrum(OneX<Float4>(), w);
            Assert::IsTrue(x7(s) > Half<Float>(), L"red high in red region", LINE_INFO());
            Assert::IsTrue(x3(s) < static_cast<Float>(0.1), L"red low in blue-green region", LINE_INFO());
        }

        TEST_METHOD(primaryGreenHighInGreenRegion)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto s = rgbToSpectrum(OneY<Float4>(), w);
            Assert::IsTrue(x4(s) > Half<Float>(), L"green high in green region", LINE_INFO());
            Assert::IsTrue(x2(s) < static_cast<Float>(0.1), L"green low in blue region", LINE_INFO());
        }

        TEST_METHOD(allOutputsNonNegative)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto testValues = floatArray({0.0, 0.25, 0.5, 0.75, 1.0});
            for (const Float r : testValues)
            {
                for (const Float g : testValues)
                {
                    for (const Float b : testValues)
                    {
                        const auto s = rgbToSpectrum(Float4{r, g, b, Zero<Float>()}, w);
                        const Float vals[] = {x1(s), x2(s), x3(s), x4(s), x5(s), x6(s), x7(s), x8(s)};
                        for (const auto lane : vals)
                        {
                            Assert::IsTrue(lane >= Zero<Float>(), L"non-negative output", LINE_INFO());
                        }
                    }
                }
            }
        }

        TEST_METHOD(grayIsHalfOfWhite)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto white = rgbToSpectrum(zeroW(One<Float4>()), w);
            const auto gray = rgbToSpectrum(zeroW(Half<Float4>()), w);
            Assert::AreEqual(
                x1(white) * Half<Float>(), x1(gray), static_cast<Float>(0.01), L"gray = 0.5 * white", LINE_INFO()
            );
            Assert::AreEqual(
                x4(white) * Half<Float>(), x4(gray), static_cast<Float>(0.01), L"gray = 0.5 * white lane 3", LINE_INFO()
            );
        }

        TEST_METHOD(yellowHighInRedAndGreenRegions)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto s = rgbToSpectrum(Float4{One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()}, w);
            Assert::IsTrue(x5(s) > Half<Float>(), L"yellow high in orange region", LINE_INFO());
            Assert::IsTrue(x7(s) > Half<Float>(), L"yellow high in red region", LINE_INFO());
            Assert::IsTrue(x2(s) < static_cast<Float>(0.1), L"yellow low in blue region", LINE_INFO());
        }

        TEST_METHOD(scalesLinearly)
        {
            const auto w = wavelengthsAt(static_cast<Float>(405));
            const auto half = rgbToSpectrum(Float4{Half<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}, w);
            const auto full = rgbToSpectrum(OneX<Float4>(), w);
            Assert::AreEqual(
                x4(full), Two<Float>() * x4(half), static_cast<Float>(0.01), L"linear scaling", LINE_INFO()
            );
        }

        TEST_METHOD(primaryBlueHighInBlueRegion)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto s = rgbToSpectrum(OneZ<Float4>(), w);
            Assert::IsTrue(x2(s) > Half<Float>(), L"blue high in blue region", LINE_INFO());
            Assert::IsTrue(x7(s) < static_cast<Float>(0.1), L"blue low in red region", LINE_INFO());
        }

        TEST_METHOD(cyanHighInBlueAndGreenRegions)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto s = rgbToSpectrum(Float4{Zero<Float>(), One<Float>(), One<Float>(), Zero<Float>()}, w);
            Assert::IsTrue(x2(s) > Half<Float>(), L"cyan high in blue region", LINE_INFO());
            Assert::IsTrue(x4(s) > Half<Float>(), L"cyan high in green region", LINE_INFO());
        }

        TEST_METHOD(magentaHighInRedAndBlueRegions)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto s = rgbToSpectrum(Float4{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()}, w);
            Assert::IsTrue(x1(s) > Half<Float>(), L"magenta high at 380nm", LINE_INFO());
            Assert::IsTrue(x7(s) > Half<Float>(), L"magenta high in red region", LINE_INFO());
        }

        TEST_METHOD(reflectancesStayWithinZeroAndOne)
        {
            // every RGB reflectance of a grid, and one beyond white (an HDR texture's), at hero wavelengths across the
            // visible range
            const auto values = floatArray({0.0, 0.25, 0.5, 0.75, 1.0, 1.5});
            // 380 to 767.5 nm in steps of 12.5
            for (auto step = Zero<ASizeT>(); step < 32; ++step)
            {
                const auto hero = static_cast<Float>(380) + static_cast<Float>(12.5) * static_cast<Float>(step);
                const auto basis = smitsBasisAt(wavelengthsAt(hero));
                for (const Float r : values)
                {
                    for (const Float g : values)
                    {
                        for (const Float b : values)
                        {
                            const auto s = rgbToReflectance(Float4{r, g, b, Zero<Float>()}, basis);
                            Assert::IsTrue(allTrue(s >= Zero<Float8>()), L"at least 0", LINE_INFO());
                            Assert::IsTrue(allTrue(s <= One<Float8>()), L"at most 1", LINE_INFO());
                        }
                    }
                }
            }
        }

        TEST_METHOD(whiteReflectanceIsAboutOne)
        {
            // Smits' white upsamples to 1.06 at every wavelength; as a reflectance it is 1 at its brightest
            auto brightest = Zero<Float>();
            // 380 to 767.5 nm in steps of 12.5
            for (auto step = Zero<ASizeT>(); step < 32; ++step)
            {
                const auto hero = static_cast<Float>(380) + static_cast<Float>(12.5) * static_cast<Float>(step);
                const auto s = rgbToReflectance(zeroW(One<Float4>()), smitsBasisAt(wavelengthsAt(hero)));
                Assert::IsTrue(allTrue(s >= Float8(static_cast<Float>(0.995))), L"about 1", LINE_INFO());
                brightest = max(brightest, spectralMax(s));
            }
            Assert::AreEqual(One<Float>(), brightest, static_cast<Float>(1e-4), L"1 at its brightest", LINE_INFO());
            const auto light = rgbToSpectrum(zeroW(One<Float4>()), wavelengthsAt(static_cast<Float>(500)));
            Assert::AreEqual(
                static_cast<Float>(1.06), x1(light), static_cast<Float>(0.005), L"a light's white as before",
                LINE_INFO()
            );
        }

        TEST_METHOD(whiteReflectanceUnderD65LooksWhite)
        {
            // the display white: a white surface under D65 (the white of sRGB) displays as equal RGB channels, at the
            // illuminant's luminance
            auto xyz = Zero<Float4>();
            auto illuminantXYZ = Zero<Float4>();
            // 380 to 429 nm
            for (auto step = Zero<ASizeT>(); step < 50; ++step)
            {
                const auto hero = static_cast<Float>(380 + step);
                const auto wavelengths = wavelengthsAt(hero);
                const auto context = makeXYZContext(hero);
                const auto d65 = illuminantAt(Illuminant::D65, wavelengths);
                const auto white = rgbToReflectance(zeroW(One<Float4>()), smitsBasisAt(wavelengths));
                xyz += spectrumToXYZ(Spectrum{white * d65}, context);
                illuminantXYZ += spectrumToXYZ(Spectrum{d65}, context);
            }
            const auto rgb = color::XYZToSRGBLinear() * xyz;
            Assert::AreEqual(x(rgb), y(rgb), static_cast<Float>(0.01) * y(rgb), L"red as green", LINE_INFO());
            Assert::AreEqual(z(rgb), y(rgb), static_cast<Float>(0.01) * y(rgb), L"blue as green", LINE_INFO());
            Assert::AreEqual(
                y(illuminantXYZ), y(xyz), static_cast<Float>(0.005) * y(illuminantXYZ), L"all of its light", LINE_INFO()
            );
        }

        // The display colour of an RGB light: its spectrum's XYZ over the hero wavelengths of one wavelength step (1 nm
        // apart, which sample the visible range evenly), in linear sRGB
        static Float4 displayedLight(const Float4& rgb)
        {
            auto xyz = Zero<Float4>();
            constexpr auto Steps = 50;
            for (auto step = 0; step < Steps; ++step)
            {
                const auto hero = LAMBDA_MIN + DELTA_LAMBDA * static_cast<Float>(step) / static_cast<Float>(Steps);
                const auto light = rgbToIlluminant(rgb, smitsBasisAt(wavelengthsAt(hero)));
                xyz += spectrumToXYZ(Spectrum{light}, makeXYZContext(hero));
            }
            return color::XYZToSRGBLinear() * (xyz / Float4(static_cast<Float>(Steps)));
        }

        TEST_METHOD(rgbLightOfWhiteDisplaysAsSRGBWhite)
        {
            // D65 of luminance 1, not Smits' flat white (illuminant E: sRGB-linear 1.28, 1.01, 0.97)
            const auto white = displayedLight(zeroW(One<Float4>()));
            Assert::AreEqual(One<Float>(), y(white), static_cast<Float>(0.002), L"green", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(white), static_cast<Float>(0.01), L"red", LINE_INFO());
            Assert::AreEqual(One<Float>(), z(white), static_cast<Float>(0.01), L"blue", LINE_INFO());
            const auto bright = displayedLight(zeroW(Float4(static_cast<Float>(4))));
            Assert::AreEqual(
                static_cast<Float>(4) * y(white), y(bright), static_cast<Float>(1e-3), L"scales, unclamped", LINE_INFO()
            );
        }

        TEST_METHOD(rgbLightDisplaysAsItsColour)
        {
            // the Cornell box's warm white (about 4000 K in linear sRGB)
            const auto warmWhite =
                Float4{static_cast<Float>(1.406), static_cast<Float>(0.927), static_cast<Float>(0.532), Zero<Float>()};
            const auto displayed = displayedLight(warmWhite);
            Assert::AreEqual(x(warmWhite), x(displayed), static_cast<Float>(0.03) * x(warmWhite), L"red", LINE_INFO());
            Assert::AreEqual(
                y(warmWhite), y(displayed), static_cast<Float>(0.03) * y(warmWhite), L"green", LINE_INFO()
            );
            Assert::AreEqual(z(warmWhite), z(displayed), static_cast<Float>(0.03) * z(warmWhite), L"blue", LINE_INFO());
        }

        TEST_METHOD(wrappedWavelengthsProduceValidOutput)
        {
            const auto w = wavelengthsAt(static_cast<Float>(740));
            const auto s = rgbToSpectrum(zeroW(Half<Float4>()), w);
            const Float vals[] = {x1(s), x2(s), x3(s), x4(s), x5(s), x6(s), x7(s), x8(s)};
            for (const auto lane : vals)
            {
                Assert::IsTrue(lane >= Zero<Float>(), L"non-negative with wrapped wavelengths", LINE_INFO());
            }
        }
    };
}
