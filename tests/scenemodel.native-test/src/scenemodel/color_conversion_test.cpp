#include "scenemodel_tests.h"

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
            const Float3 encoded{0.f, 0.5f, 1.f};
            assertNear(encoded, linearToSRGB(srgbToLinear(encoded)), 1e-5f, L"round trip");
            // the middle grey of the display is about 21.4 % linear
            Assert::AreEqual(0.2140f, srgbToLinear(encoded)[1], 1e-3f, L"0.5 decoded", LINE_INFO());
            Assert::AreEqual(-srgbToLinear(Float3(0.5f, 0.f, 0.f))[0], srgbToLinear(Float3(-0.5f, 0.f, 0.f))[0], 1e-7f,
                             L"mirrored for negative values", LINE_INFO());
        }

        TEST_METHOD(hsvRoundTripsAndKnowsThePrimaries)
        {
            assertNear(Float3(1.f, 0.f, 0.f), hsvToRGB(Float3(0.f, 1.f, 1.f)), 1e-6f, L"red");
            assertNear(Float3(0.f, 1.f, 0.f), hsvToRGB(Float3(120.f, 1.f, 1.f)), 1e-6f, L"green");
            assertNear(Float3(0.f, 0.f, 1.f), hsvToRGB(Float3(240.f, 1.f, 1.f)), 1e-6f, L"blue");
            assertNear(Float3(1.f, 0.f, 0.f), hsvToRGB(Float3(360.f, 1.f, 1.f)), 1e-6f, L"hue wraps");
            const Float3 rgb{0.2f, 0.7f, 0.4f};
            assertNear(rgb, hsvToRGB(rgbToHSV(rgb)), 1e-5f, L"round trip");
        }

        TEST_METHOD(whiteHasLuminanceOneAndTheChromaticityOfD65)
        {
            Assert::AreEqual(1.f, luminance(Float3(1.f, 1.f, 1.f)), 1e-5f, L"luminance", LINE_INFO());
            const auto xyY = xyzToXyY(linearSRGBToXYZ(Float3(1.f, 1.f, 1.f)));
            Assert::AreEqual(0.3127f, xyY[0], 1e-3f, L"x", LINE_INFO());
            Assert::AreEqual(0.3290f, xyY[1], 1e-3f, L"y", LINE_INFO());
        }

        TEST_METHOD(xyzAndXyYRoundTrip)
        {
            const Float3 rgb{0.3f, 0.6f, 0.1f};
            assertNear(rgb, xyzToLinearSRGB(linearSRGBToXYZ(rgb)), 1e-4f, L"linear sRGB through XYZ");
            const auto xyz = linearSRGBToXYZ(rgb);
            assertNear(xyz, xyYToXYZ(xyzToXyY(xyz)), 1e-5f, L"XYZ through xyY");
        }

        TEST_METHOD(illuminantsHaveLuminanceOneAndTheirChromaticities)
        {
            const auto d65 = xyzToXyY(illuminantXYZ(ColorSpace::D65, Zero<Float>()));
            Assert::AreEqual(1.f, d65[2], 1e-5f, L"D65 luminance", LINE_INFO());
            Assert::AreEqual(0.3127f, d65[0], 3e-3f, L"D65 x", LINE_INFO());
            Assert::AreEqual(0.3290f, d65[1], 3e-3f, L"D65 y", LINE_INFO());
            const auto a = xyzToXyY(illuminantXYZ(ColorSpace::IlluminantA, Zero<Float>()));
            Assert::AreEqual(0.4476f, a[0], 3e-3f, L"A x", LINE_INFO());
            Assert::AreEqual(0.4074f, a[1], 3e-3f, L"A y", LINE_INFO());
            // a 2856 K blackbody is illuminant A
            const auto planck = xyzToXyY(illuminantXYZ(ColorSpace::Blackbody, 2856.f));
            Assert::AreEqual(a[0], planck[0], 2e-3f, L"2856 K x", LINE_INFO());
            Assert::AreEqual(a[1], planck[1], 2e-3f, L"2856 K y", LINE_INFO());
        }

        TEST_METHOD(correlatedColorTemperatureFindsTheBlackbody)
        {
            for (const auto kelvin : {1900.f, 3000.f, 5500.f, 10000.f})
            {
                const auto found = correlatedColorTemperature(illuminantXYZ(ColorSpace::Blackbody, kelvin));
                Assert::AreEqual(kelvin, found, kelvin * 0.01f, L"temperature", LINE_INFO());
            }
            // D65's correlated colour temperature is about 6504 K
            Assert::AreEqual(6504.f, correlatedColorTemperature(illuminantXYZ(ColorSpace::D65, Zero<Float>())), 100.f,
                             L"D65", LINE_INFO());
        }

        TEST_METHOD(convertColorKeepsTheColour)
        {
            const Color picked{ColorSpace::SRGB, Float3(1.f, 0.5f, 0.25f)};
            const auto linear = toLinearSRGB(picked);
            for (const auto space : {ColorSpace::LinearSRGB, ColorSpace::XYZ, ColorSpace::XyY, ColorSpace::HSV})
            {
                const auto converted = convertColor(picked, space);
                Assert::IsTrue(converted.space == space, L"space", LINE_INFO());
                assertNear(linear, toLinearSRGB(converted), 1e-4f, L"same colour");
                assertNear(picked.values, convertColor(converted, ColorSpace::SRGB).values, 1e-4f, L"back to sRGB");
            }
            const auto warm = convertColor(Color::blackbody(3000.f), ColorSpace::Blackbody);
            Assert::AreEqual(3000.f, warm.values[0], L"same space unchanged", LINE_INFO());
            const auto temperature = convertColor(
                convertColor(Color::blackbody(4000.f), ColorSpace::LinearSRGB), ColorSpace::Blackbody
            );
            Assert::AreEqual(4000.f, temperature.values[0], 40.f, L"blackbody through linear sRGB", LINE_INFO());
            Assert::AreEqual(1.f, luminance(convertColor(Color::illuminant(ColorSpace::D65), ColorSpace::LinearSRGB).values),
                             1e-4f, L"spectral colours at luminance 1", LINE_INFO());
        }
    };
}
