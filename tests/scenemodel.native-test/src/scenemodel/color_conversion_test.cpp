#include "scenemodel_tests.h"

#include <raytracing/common/float_array.h>

namespace scenemodel::test
{
    namespace
    {
        void assertNear(const Float3& expected, const Float3& actual, const Float tolerance, const wchar_t* message)
        {
            for (auto index = Zero<ASizeT>(); index < 3; ++index)
            {
                Assert::AreEqual(expected[index], actual[index], tolerance, message, LINE_INFO());
            }
        }
    }

    TEST_CLASS (ColorConversionTest)
    {
        public
        :
        TEST_METHOD(srgbTransferRoundTrips)
        {
            const Float3 encoded{Zero<Float>(), Half<Float>(), One<Float>()};
            assertNear(encoded, linearToSRGB(srgbToLinear(encoded)), static_cast<Float>(1e-5), L"round trip");
            // the middle grey of the display is about 21.4 % linear
            Assert::AreEqual(
                static_cast<Float>(0.2140), srgbToLinear(encoded)[1], static_cast<Float>(1e-3), L"0.5 decoded",
                LINE_INFO()
            );
            Assert::AreEqual(
                -srgbToLinear(Float3(Half<Float>(), Zero<Float>(), Zero<Float>()))[0],
                srgbToLinear(Float3(-Half<Float>(), Zero<Float>(), Zero<Float>()))[0], static_cast<Float>(1e-7),
                L"mirrored for negative values", LINE_INFO()
            );
        }

        TEST_METHOD(hsvRoundTripsAndKnowsThePrimaries)
        {
            assertNear(
                OneX<Float3>(), hsvToRGB(Float3(Zero<Float>(), One<Float>(), One<Float>())), static_cast<Float>(1e-6),
                L"red"
            );
            assertNear(
                OneY<Float3>(), hsvToRGB(Float3(static_cast<Float>(120), One<Float>(), One<Float>())),
                static_cast<Float>(1e-6), L"green"
            );
            assertNear(
                OneZ<Float3>(), hsvToRGB(Float3(static_cast<Float>(240), One<Float>(), One<Float>())),
                static_cast<Float>(1e-6), L"blue"
            );
            assertNear(
                OneX<Float3>(), hsvToRGB(Float3(static_cast<Float>(360), One<Float>(), One<Float>())),
                static_cast<Float>(1e-6), L"hue wraps"
            );
            const Float3 rgb{static_cast<Float>(0.2), static_cast<Float>(0.7), static_cast<Float>(0.4)};
            assertNear(rgb, hsvToRGB(rgbToHSV(rgb)), static_cast<Float>(1e-5), L"round trip");
        }

        TEST_METHOD(whiteHasLuminanceOneAndTheChromaticityOfD65)
        {
            Assert::AreEqual(
                One<Float>(), luminance(One<Float3>()), static_cast<Float>(1e-5), L"luminance", LINE_INFO()
            );
            const auto xyY = xyzToXyY(linearSRGBToXYZ(One<Float3>()));
            Assert::AreEqual(static_cast<Float>(0.3127), xyY[0], static_cast<Float>(1e-3), L"x", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3290), xyY[1], static_cast<Float>(1e-3), L"y", LINE_INFO());
        }

        TEST_METHOD(xyzAndXyYRoundTrip)
        {
            const Float3 rgb{static_cast<Float>(0.3), static_cast<Float>(0.6), static_cast<Float>(0.1)};
            assertNear(
                rgb, xyzToLinearSRGB(linearSRGBToXYZ(rgb)), static_cast<Float>(1e-4), L"linear sRGB through XYZ"
            );
            const auto xyz = linearSRGBToXYZ(rgb);
            assertNear(xyz, xyYToXYZ(xyzToXyY(xyz)), static_cast<Float>(1e-5), L"XYZ through xyY");
        }

        TEST_METHOD(illuminantsHaveLuminanceOneAndTheirChromaticities)
        {
            const auto d65 = xyzToXyY(illuminantXYZ(ColorSpace::D65, Zero<Float>()));
            Assert::AreEqual(One<Float>(), d65[2], static_cast<Float>(1e-5), L"D65 luminance", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3127), d65[0], static_cast<Float>(3e-3), L"D65 x", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3290), d65[1], static_cast<Float>(3e-3), L"D65 y", LINE_INFO());
            const auto a = xyzToXyY(illuminantXYZ(ColorSpace::IlluminantA, Zero<Float>()));
            Assert::AreEqual(static_cast<Float>(0.4476), a[0], static_cast<Float>(3e-3), L"A x", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4074), a[1], static_cast<Float>(3e-3), L"A y", LINE_INFO());
            // a 2856 K blackbody is illuminant A
            const auto planck = xyzToXyY(illuminantXYZ(ColorSpace::Blackbody, static_cast<Float>(2856)));
            Assert::AreEqual(a[0], planck[0], static_cast<Float>(2e-3), L"2856 K x", LINE_INFO());
            Assert::AreEqual(a[1], planck[1], static_cast<Float>(2e-3), L"2856 K y", LINE_INFO());
        }

        TEST_METHOD(correlatedColorTemperatureFindsTheBlackbody)
        {
            for (const auto kelvin : raytracer::floatArray({1900, 3000, 5500, 10000}))
            {
                const auto found = correlatedColorTemperature(illuminantXYZ(ColorSpace::Blackbody, kelvin));
                Assert::AreEqual(kelvin, found, kelvin * static_cast<Float>(0.01), L"temperature", LINE_INFO());
            }
            // D65's correlated colour temperature is about 6504 K
            Assert::AreEqual(
                static_cast<Float>(6504), correlatedColorTemperature(illuminantXYZ(ColorSpace::D65, Zero<Float>())),
                static_cast<Float>(100), L"D65", LINE_INFO()
            );
        }

        TEST_METHOD(convertColorKeepsTheColour)
        {
            const Color picked{ColorSpace::SRGB, Float3(One<Float>(), Half<Float>(), static_cast<Float>(0.25))};
            const auto linear = toLinearSRGB(picked);
            for (const auto space : {ColorSpace::LinearSRGB, ColorSpace::XYZ, ColorSpace::XyY, ColorSpace::HSV})
            {
                const auto converted = convertColor(picked, space);
                Assert::IsTrue(converted.space == space, L"space", LINE_INFO());
                assertNear(linear, toLinearSRGB(converted), static_cast<Float>(1e-4), L"same colour");
                assertNear(
                    picked.values, convertColor(converted, ColorSpace::SRGB).values, static_cast<Float>(1e-4),
                    L"back to sRGB"
                );
            }
            const auto warm = convertColor(Color::blackbody(static_cast<Float>(3000)), ColorSpace::Blackbody);
            Assert::AreEqual(static_cast<Float>(3000), warm.values[0], L"same space unchanged", LINE_INFO());
            const auto temperature = convertColor(
                convertColor(Color::blackbody(static_cast<Float>(4000)), ColorSpace::LinearSRGB), ColorSpace::Blackbody
            );
            Assert::AreEqual(
                static_cast<Float>(4000), temperature.values[0], static_cast<Float>(40),
                L"blackbody through linear sRGB", LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(),
                luminance(convertColor(Color::illuminant(ColorSpace::D65), ColorSpace::LinearSRGB).values),
                static_cast<Float>(1e-4), L"spectral colours at luminance 1", LINE_INFO()
            );
        }
    };
}
