#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include "raytracing/shading/color/primaries.h"
#include "raytracing/shading/spectral/RGBUpsampling.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/illuminants.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

#include <random>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (RGBUpsamplingTest)
    {
        // The display colour of a spectrum per wavelength set: its XYZ over the hero wavelengths of one wavelength
        // step (1 nm apart, which sample the visible range evenly), in linear sRGB
        template <typename SpectrumOf>
        static Float4 displayed(const SpectrumOf& spectrumOf)
        {
            auto xyz = Zero<Float4>();
            constexpr auto Steps = 50;
            for (auto step = 0; step < Steps; ++step)
            {
                const auto hero = LAMBDA_MIN + DELTA_LAMBDA * static_cast<Float>(step) / static_cast<Float>(Steps);
                xyz += spectrumToXYZ(Spectrum{spectrumOf(upsamplingAt(wavelengthsAt(hero)))}, makeXYZContext(hero));
            }
            return color::XYZToSRGBLinear() * (xyz / Float4(static_cast<Float>(Steps)));
        }

        // A reflectance's display colour under D65 of luminance 1
        static Float4 displayedReflectance(const Float4& rgb)
        {
            return displayed([&rgb](const RGBUpsampling& upsampling)
                             { return rgbToReflectance(rgb, upsampling) * upsampling.illuminant; });
        }

        static Float4 displayedLight(const Float4& rgb)
        {
            return displayed([&rgb](const RGBUpsampling& upsampling) { return rgbToIlluminant(rgb, upsampling); });
        }

        static void assertDisplays(const Float4& expected, const Float4& actual, const Float tolerance)
        {
            Assert::AreEqual(x(expected), x(actual), tolerance, L"red", LINE_INFO());
            Assert::AreEqual(y(expected), y(actual), tolerance, L"green", LINE_INFO());
            Assert::AreEqual(z(expected), z(actual), tolerance, L"blue", LINE_INFO());
        }

    public:
        TEST_METHOD(normalizesTheWavelengthsOverTheVisibleRange)
        {
            const auto wavelengths = wavelengthsAt(static_cast<Float>(430));
            const auto upsampling = upsamplingAt(wavelengths);
            Assert::IsTrue(
                allTrue(abs(upsampling.normalized * Float8(LAMBDA_RANGE) + Float8(LAMBDA_MIN) - wavelengths) <
                        Float8(static_cast<Float>(1e-3))),
                L"0 at LAMBDA_MIN, 1 at LAMBDA_MAX", LINE_INFO()
            );
        }

        TEST_METHOD(greysAreFlat)
        {
            // their value at every wavelength, also beyond white where they aren't reflectances
            const auto upsampling = upsamplingAt(wavelengthsAt(static_cast<Float>(397)));
            for (const auto value : floatArray({0.0, 0.18, 0.5, 1.0}))
            {
                const auto grey = zeroW(Float4(value));
                Assert::IsTrue(
                    allTrue(rgbToReflectance(grey, upsampling) == Float8(value)), L"reflectance", LINE_INFO()
                );
                Assert::IsTrue(allTrue(rgbToUnbounded(grey, upsampling) == Float8(value)), L"unbounded", LINE_INFO());
            }
            const auto bright = zeroW(Float4(static_cast<Float>(3)));
            Assert::IsTrue(allTrue(rgbToReflectance(bright, upsampling) == One<Float8>()), L"at most 1", LINE_INFO());
            Assert::IsTrue(
                allTrue(rgbToUnbounded(bright, upsampling) == Float8(static_cast<Float>(3))), L"unbounded",
                LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(rgbToUnbounded(zeroW(Float4(-Half<Float>())), upsampling) == Zero<Float8>()),
                L"negative channels as 0", LINE_INFO()
            );
        }

        TEST_METHOD(primariesAndSecondariesLieInTheirRanges)
        {
            // lanes at 380, 430, 480, 530, 580, 630, 680 and 730 nm
            const auto upsampling = upsamplingAt(wavelengthsAt(static_cast<Float>(380)));
            const auto red = rgbToReflectance(OneX<Float4>(), upsampling);
            Assert::IsTrue(red[6] > static_cast<Float>(0.9) && red[2] < static_cast<Float>(0.1), L"red", LINE_INFO());
            const auto green = rgbToReflectance(OneY<Float4>(), upsampling);
            Assert::IsTrue(
                green[3] > static_cast<Float>(0.9) && green[1] < static_cast<Float>(0.1) &&
                    green[6] < static_cast<Float>(0.1),
                L"green", LINE_INFO()
            );
            const auto blue = rgbToReflectance(OneZ<Float4>(), upsampling);
            Assert::IsTrue(
                blue[1] > static_cast<Float>(0.9) && blue[6] < static_cast<Float>(0.1), L"blue", LINE_INFO()
            );
            const auto yellow =
                rgbToReflectance(Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()), upsampling);
            Assert::IsTrue(
                yellow[4] > static_cast<Float>(0.9) && yellow[6] > static_cast<Float>(0.9) &&
                    yellow[1] < static_cast<Float>(0.1),
                L"yellow", LINE_INFO()
            );
            const auto cyan =
                rgbToReflectance(Float4(Zero<Float>(), One<Float>(), One<Float>(), Zero<Float>()), upsampling);
            Assert::IsTrue(
                cyan[1] > static_cast<Float>(0.9) && cyan[3] > static_cast<Float>(0.9) &&
                    cyan[6] < static_cast<Float>(0.1),
                L"cyan", LINE_INFO()
            );
            const auto magenta =
                rgbToReflectance(Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()), upsampling);
            Assert::IsTrue(
                magenta[1] > static_cast<Float>(0.9) && magenta[6] > static_cast<Float>(0.9) &&
                    magenta[3] < static_cast<Float>(0.1),
                L"magenta", LINE_INFO()
            );
        }

        TEST_METHOD(reflectancesStayWithinZeroAndOne)
        {
            // every RGB reflectance of a grid, and ones beyond white (an HDR texture's) and below black, at hero
            // wavelengths across the visible range
            const auto values = floatArray({-0.5, 0.0, 0.25, 0.5, 0.75, 1.0, 1.5});
            // 380 to 767.5 nm in steps of 12.5
            for (auto step = Zero<ASizeT>(); step < 32; ++step)
            {
                const auto hero = static_cast<Float>(380) + static_cast<Float>(12.5) * static_cast<Float>(step);
                const auto upsampling = upsamplingAt(wavelengthsAt(hero));
                for (const Float r : values)
                {
                    for (const Float g : values)
                    {
                        for (const Float b : values)
                        {
                            const auto s = rgbToReflectance(Float4{r, g, b, Zero<Float>()}, upsampling);
                            Assert::IsTrue(allTrue(s >= Zero<Float8>()), L"at least 0", LINE_INFO());
                            Assert::IsTrue(allTrue(s <= One<Float8>()), L"at most 1", LINE_INFO());
                        }
                    }
                }
            }
        }

        TEST_METHOD(reflectancesKeepTheirColourUnderD65)
        {
            // Jakob and Hanika's spectra reproduce every colour of sRGB: under D65 a reflectance displays as its RGB
            // times the white's display colour (the renderer's D65 and matrix: white within half a percent of 1)
            const auto white = displayedReflectance(zeroW(One<Float4>()));
            assertDisplays(zeroW(One<Float4>()), white, static_cast<Float>(0.005));
            std::mt19937 random(11);
            std::uniform_real_distribution<float> unit(0.f, 1.f);
            for (auto i = 0; i < 200; ++i)
            {
                auto rgb = Float4(
                    static_cast<Float>(unit(random)), static_cast<Float>(unit(random)),
                    static_cast<Float>(unit(random)), Zero<Float>()
                );
                // the saturated ones too: a channel 0 and another 1
                if (i % 4 == 0)
                {
                    rgb = blend<false, true, false, false>(
                        blend<true, false, false, false>(rgb, One<Float4>()), Zero<Float4>()
                    );
                }
                assertDisplays(rgb * white, displayedReflectance(rgb), static_cast<Float>(0.002));
            }
        }

        TEST_METHOD(unboundedValuesScale)
        {
            // twice the largest channel scales a reflectance of a largest channel of 1/2: the same spectrum, scaled
            const auto upsampling = upsamplingAt(wavelengthsAt(static_cast<Float>(412)));
            const auto lengths =
                Float4(static_cast<Float>(3.67), static_cast<Float>(1.37), static_cast<Float>(0.68), Zero<Float>());
            const auto spectrum = rgbToUnbounded(lengths, upsampling);
            Assert::IsTrue(
                allTrue(rgbToUnbounded(lengths * Float4(static_cast<Float>(4)), upsampling) ==
                        spectrum * Float8(static_cast<Float>(4))),
                L"times 4", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(spectrum == rgbToReflectance(lengths / Float4(static_cast<Float>(7.34)), upsampling) *
                                        Float8(static_cast<Float>(7.34))),
                L"a reflectance of 1/2 scaled", LINE_INFO()
            );
        }

        // A colour prepared once gives what upsampling its RGB gives, bit for bit: greys, black, white, colours, values
        // beyond [0, 1], as a reflectance, without a bound and as a light
        TEST_METHOD(preparedColoursGiveTheSameSpectra)
        {
            std::vector<Float4> colours{
                Zero<Float4>(), zeroW(One<Float4>()), zeroW(Float4(static_cast<Float>(0.3))),
                zeroW(Float4(static_cast<Float>(7.5))),
                Float4(static_cast<Float>(0.8), static_cast<Float>(0.2), static_cast<Float>(0.1), Zero<Float>()),
                Float4(static_cast<Float>(0.1), static_cast<Float>(0.9), static_cast<Float>(0.3), Zero<Float>()),
                Float4(static_cast<Float>(0.2), static_cast<Float>(0.3), static_cast<Float>(0.95), One<Float>()),
                Float4(static_cast<Float>(1.406), static_cast<Float>(0.927), static_cast<Float>(0.532), Zero<Float>()),
                Float4(static_cast<Float>(-0.1), Half<Float>(), Two<Float>(), Zero<Float>())
            };
            std::mt19937 random(5);
            std::uniform_real_distribution<float> unit(0.f, 1.f);
            for (auto i = 0; i < 100; ++i)
            {
                const auto rgb = Float4(
                    static_cast<Float>(unit(random)), static_cast<Float>(unit(random)),
                    static_cast<Float>(unit(random)), Zero<Float>()
                );
                colours.push_back(i % 3 == 0 ? rgb * rgb * rgb : rgb);
            }
            for (const auto hero : {383, 437, 512, 611})
            {
                const auto upsampling = upsamplingAt(wavelengthsAt(static_cast<Float>(hero)));
                for (const auto& rgb : colours)
                {
                    Assert::IsTrue(
                        allTrue(
                            colourSpectrum(reflectanceColour(rgb), upsampling) == rgbToReflectance(rgb, upsampling)
                        ),
                        L"a reflectance", LINE_INFO()
                    );
                    const auto unbounded = colourSpectrum(unboundedColour(rgb), upsampling);
                    Assert::IsTrue(allTrue(unbounded == rgbToUnbounded(rgb, upsampling)), L"unbounded", LINE_INFO());
                    Assert::IsTrue(
                        allTrue(unbounded * upsampling.illuminant == rgbToIlluminant(rgb, upsampling)), L"a light",
                        LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(rgbLightOfWhiteDisplaysAsSRGBWhite)
        {
            // D65 of luminance 1
            const auto white = displayedLight(zeroW(One<Float4>()));
            Assert::AreEqual(One<Float>(), y(white), static_cast<Float>(0.002), L"green", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(white), static_cast<Float>(0.005), L"red", LINE_INFO());
            Assert::AreEqual(One<Float>(), z(white), static_cast<Float>(0.005), L"blue", LINE_INFO());
            const auto bright = displayedLight(zeroW(Float4(static_cast<Float>(4))));
            Assert::AreEqual(
                static_cast<Float>(4) * y(white), y(bright), static_cast<Float>(1e-3), L"scales, unclamped", LINE_INFO()
            );
        }

        TEST_METHOD(rgbLightDisplaysAsItsColour)
        {
            // the Cornell box's warm white (about 4000 K in linear sRGB) and a saturated blue light
            const auto white = displayedLight(zeroW(One<Float4>()));
            const auto warmWhite =
                Float4{static_cast<Float>(1.406), static_cast<Float>(0.927), static_cast<Float>(0.532), Zero<Float>()};
            assertDisplays(warmWhite * white, displayedLight(warmWhite), static_cast<Float>(0.005));
            const auto blue =
                Float4{static_cast<Float>(0.1), static_cast<Float>(0.2), static_cast<Float>(5), Zero<Float>()};
            assertDisplays(blue * white, displayedLight(blue), static_cast<Float>(0.01));
        }
    };
}
