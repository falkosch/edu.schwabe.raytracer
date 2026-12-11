#include "scenemodel_tests.h"

#include <raytracing/common/float_array.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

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
        // A measured spectrum's colour is the light of D65 it reflects: a flat one D65's chromaticity at its value
        TEST_METHOD(measuredSpectraHaveTheirColourUnderD65)
        {
            const auto flat = [](const Float value)
            {
                return Color::ofSpectrum(std::make_shared<const SpectrumTable>(
                    SpectrumTable{{}, static_cast<Float>(380), Zero<Float>(), {value}}
                ));
            };
            const auto white = xyzToXyY(toXYZ(flat(One<Float>())));
            Assert::AreEqual(static_cast<Float>(0.3127), x(white), static_cast<Float>(5e-4), L"D65's x", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3290), y(white), static_cast<Float>(5e-4), L"D65's y", LINE_INFO());
            Assert::AreEqual(One<Float>(), z(white), static_cast<Float>(1e-4), L"luminance 1", LINE_INFO());
            assertNear(Float3(Half<Float>()), toLinearSRGB(flat(Half<Float>())), static_cast<Float>(2e-3), L"grey");
            assertNear(Zero<Float3>(), toXYZ(Color::ofSpectrum(nullptr)), Zero<Float>(), L"no table");
            Assert::IsFalse(isSpectral(ColorSpace::Spectrum), L"of its own luminance", LINE_INFO());
        }

        // A colour picked as a spectrum is its reflectance spectrum every 10 nm, of about its colour; one brighter
        // than white keeps its proportions, scaled
        TEST_METHOD(coloursConvertToTheirReflectanceSpectrum)
        {
            const auto picked =
                Color::linearSRGB(static_cast<Float>(0.6), static_cast<Float>(0.3), static_cast<Float>(0.1));
            const auto measured = convertColor(picked, ColorSpace::Spectrum);
            Assert::IsTrue(measured.space == ColorSpace::Spectrum && measured.spectrum, L"a spectrum", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(380), measured.spectrum->first, L"from 380 nm", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(10), measured.spectrum->step, L"every 10 nm", LINE_INFO());
            Assert::AreEqual(ASizeT{41}, measured.spectrum->values.size(), L"to 780 nm", LINE_INFO());
            Assert::IsTrue(measured.spectrum->file.empty(), L"in the scene", LINE_INFO());
            for (const auto value : measured.spectrum->values)
            {
                Assert::IsTrue(value >= Zero<Float>() && value <= One<Float>(), L"a reflectance", LINE_INFO());
            }
            assertNear(picked.values, toLinearSRGB(measured), static_cast<Float>(0.02), L"about its colour");

            const auto bright = Color::linearSRGB(static_cast<Float>(4), Two<Float>(), One<Float>());
            const auto scaled = convertColor(bright, ColorSpace::Spectrum);
            const auto quarter = Float3(static_cast<Float>(0.25));
            assertNear(bright.values * quarter, toLinearSRGB(scaled) * quarter, static_cast<Float>(0.02), L"scaled");
            Assert::IsTrue(convertColor(measured, ColorSpace::Spectrum) == measured, L"the same space", LINE_INFO());
        }

        // A measured emission's colour is its own at luminance 1; colours picked as one are their light every 5 nm,
        // their highest value 1: a spectral space's own spectrum, a measured spectrum's D65 through it, another colour's
        // D65 through its reflectance spectrum (its colour as far as that has it)
        TEST_METHOD(emissionsHaveTheirColourAtLuminanceOne)
        {
            Assert::IsTrue(isSpectral(ColorSpace::Emission), L"at luminance 1", LINE_INFO());
            const auto flat = std::make_shared<const SpectrumTable>(
                SpectrumTable{{}, static_cast<Float>(380), Zero<Float>(), {Half<Float>()}}
            );
            const auto white = xyzToXyY(toXYZ(Color::ofEmission(flat)));
            const auto third = One<Float>() / static_cast<Float>(3);
            Assert::AreEqual(third, x(white), static_cast<Float>(2e-3), L"E's x", LINE_INFO());
            Assert::AreEqual(third, y(white), static_cast<Float>(2e-3), L"E's y", LINE_INFO());
            Assert::AreEqual(One<Float>(), z(white), static_cast<Float>(1e-4), L"luminance 1", LINE_INFO());
            assertNear(Zero<Float3>(), toXYZ(Color::ofEmission(nullptr)), Zero<Float>(), L"no table");

            const auto values = raytracer::floatArray({0.2, 0.6, 1.0, 0.4});
            const auto measured = Color::ofSpectrum(std::make_shared<const SpectrumTable>(SpectrumTable{
                {}, static_cast<Float>(400), static_cast<Float>(100), std::vector<Float>(values.begin(), values.end())
            }));
            const auto picked =
                Color::linearSRGB(static_cast<Float>(0.6), static_cast<Float>(0.3), static_cast<Float>(0.1));
            const std::array colors{
                Color::blackbody(static_cast<Float>(3000)), Color::illuminant(ColorSpace::D65),
                Color::ofLamp(raytracer::spectral::Lamp::F11),
                Color::narrowBand(static_cast<Float>(530), static_cast<Float>(30)), measured, picked
            };
            for (const auto& color : colors)
            {
                const auto emission = convertColor(color, ColorSpace::Emission);
                Assert::IsTrue(emission.space == ColorSpace::Emission && emission.spectrum, L"an emission", LINE_INFO());
                const auto& table = *emission.spectrum;
                Assert::AreEqual(static_cast<Float>(380), table.first, L"from 380 nm", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(5), table.step, L"every 5 nm", LINE_INFO());
                Assert::AreEqual(ASizeT{81}, table.values.size(), L"to 780 nm", LINE_INFO());
                Assert::IsTrue(table.file.empty(), L"in the scene", LINE_INFO());
                Assert::AreEqual(One<Float>(), *std::ranges::max_element(table.values), L"its highest 1", LINE_INFO());
                const auto expected = xyzToXyY(
                    toXYZ(color.space == ColorSpace::LinearSRGB ? convertColor(color, ColorSpace::Spectrum) : color)
                );
                const auto actual = xyzToXyY(toXYZ(emission));
                // a lamp's lines as their tents: within 0.003
                Assert::AreEqual(x(expected), x(actual), static_cast<Float>(3e-3), L"its x", LINE_INFO());
                Assert::AreEqual(y(expected), y(actual), static_cast<Float>(3e-3), L"its y", LINE_INFO());
                Assert::AreEqual(One<Float>(), z(actual), static_cast<Float>(1e-4), L"luminance 1", LINE_INFO());
            }
            const auto emission = convertColor(picked, ColorSpace::Emission);
            Assert::IsTrue(convertColor(emission, ColorSpace::Emission) == emission, L"the same space", LINE_INFO());
        }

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

        // Lamps and narrow bands are spectral colours of luminance 1 with their spectrum's chromaticity
        TEST_METHOD(lampsAndBandsHaveLuminanceOneAndTheirChromaticities)
        {
            Assert::IsTrue(
                isSpectral(ColorSpace::Lamp) && isSpectral(ColorSpace::NarrowBand), L"spectral", LINE_INFO()
            );
            const auto sodium = xyzToXyY(toXYZ(Color::ofLamp(raytracer::spectral::Lamp::Sodium)));
            Assert::AreEqual(One<Float>(), sodium[2], static_cast<Float>(1e-4), L"sodium's luminance", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.5698), sodium[0], static_cast<Float>(3e-3), L"sodium x", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4284), sodium[1], static_cast<Float>(3e-3), L"sodium y", LINE_INFO());
            const auto green = xyzToXyY(toXYZ(Color::narrowBand(static_cast<Float>(530), static_cast<Float>(20))));
            Assert::AreEqual(One<Float>(), green[2], static_cast<Float>(1e-4), L"the band's luminance", LINE_INFO());
            Assert::IsTrue(green[1] > static_cast<Float>(0.7), L"a saturated green", LINE_INFO());
        }

        // A colour converted to a lamp is the lamp of the nearest chromaticity: each lamp's own is itself
        TEST_METHOD(convertingToALampFindsTheNearest)
        {
            for (const auto lamp : {raytracer::spectral::Lamp::Sodium, raytracer::spectral::Lamp::F11,
                                    raytracer::spectral::Lamp::HP1, raytracer::spectral::Lamp::LED_B5})
            {
                const auto xyz = lampXYZ(lamp);
                Assert::IsTrue(nearestLamp(xyz) == lamp, L"itself", LINE_INFO());
                const auto converted = convertColor(Color{ColorSpace::XYZ, xyz}, ColorSpace::Lamp);
                Assert::IsTrue(converted == Color::ofLamp(lamp), L"through XYZ", LINE_INFO());
            }
        }

        // A colour converted to a narrow band keeps its hue and its distance from white, or comes as near to it as a
        // band of its hue can (an orange's stays saturated: the spectral locus is straight there)
        TEST_METHOD(convertingToANarrowBandKeepsHueAndPurity)
        {
            const auto distance = [](const Float3& xyY)
            {
                return std::hypot(xyY[0] - static_cast<Float>(0.3127), xyY[1] - static_cast<Float>(0.3290));
            };
            const auto hue = [](const Float3& xyY)
            {
                return std::atan2(xyY[1] - static_cast<Float>(0.3290), xyY[0] - static_cast<Float>(0.3127));
            };
            for (const auto& [picked, reachable] :
                 {std::pair{Color::linearSRGB(One<Float>(), static_cast<Float>(0.2), static_cast<Float>(0.05)), false},
                  std::pair{
                      Color::linearSRGB(static_cast<Float>(0.1), static_cast<Float>(0.8), static_cast<Float>(0.2)), true
                  },
                  std::pair{Color::linearSRGB(Half<Float>(), static_cast<Float>(0.8), Half<Float>()), true},
                  std::pair{Color::narrowBand(static_cast<Float>(470), static_cast<Float>(25)), true}})
            {
                const auto expected = xyzToXyY(toXYZ(picked));
                const auto band = convertColor(picked, ColorSpace::NarrowBand);
                Assert::IsTrue(band.space == ColorSpace::NarrowBand, L"a band", LINE_INFO());
                const auto converted = xyzToXyY(toXYZ(band));
                Assert::AreEqual(hue(expected), hue(converted), static_cast<Float>(0.01), L"hue", LINE_INFO());
                if (reachable)
                {
                    Assert::AreEqual(distance(expected), distance(converted), static_cast<Float>(5e-3), L"purity",
                                     LINE_INFO());
                }
                else
                {
                    Assert::IsTrue(distance(converted) > distance(expected), L"more saturated", LINE_INFO());
                    Assert::IsTrue(distance(converted) < static_cast<Float>(0.28), L"less than the line", LINE_INFO());
                }
            }
            // a colour paler than any band of its hue gets the widest
            const auto pale = Color::linearSRGB(static_cast<Float>(0.99), One<Float>(), static_cast<Float>(0.99));
            const auto widest = convertColor(pale, ColorSpace::NarrowBand);
            Assert::AreEqual(static_cast<Float>(400), widest.values[1], L"the widest band", LINE_INFO());
            Assert::AreEqual(hue(xyzToXyY(toXYZ(pale))), hue(xyzToXyY(toXYZ(widest))), static_cast<Float>(0.01),
                             L"its hue", LINE_INFO());
            Assert::IsTrue(distance(xyzToXyY(toXYZ(widest))) > distance(xyzToXyY(toXYZ(pale))),
                           L"as near as a band comes", LINE_INFO());
            const auto back = convertColor(Color::narrowBand(static_cast<Float>(470), static_cast<Float>(25)),
                                           ColorSpace::XYZ);
            const auto band = convertColor(back, ColorSpace::NarrowBand);
            Assert::AreEqual(static_cast<Float>(470), band.values[0], One<Float>(), L"the peak", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(25), band.values[1], One<Float>(), L"the width", LINE_INFO());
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
