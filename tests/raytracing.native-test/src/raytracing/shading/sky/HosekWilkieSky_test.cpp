#include "raytracing_tests.h"

#include <raytracing/shading/sky/HosekWilkieSky.h>

#include <cmath>
#include <numbers>

namespace raytracer::test
{
    using sky::HosekWilkieSky;

    namespace
    {
        // Values of the authors' reference code (ArHosekSkyModel.c 1.4a, spectral), ported to Python and run in
        // double precision. Angles in degrees, wavelengths in nm.

        // The sky's radiance towards a direction at the zenith angle theta and the azimuth phi from the sun's
        struct SkyRadiance
        {
            double elevation, turbidity, albedo, theta, phi, wavelength, radiance;
        };
        constexpr SkyRadiance SkyRadiances[] = {
            {30.0, 3.0, 0.2, 0.0, 0.0, 400.0, 0.0638417424},     {30.0, 3.0, 0.2, 0.0, 0.0, 420.0, 0.0634114702},
            {30.0, 3.0, 0.2, 0.0, 0.0, 560.0, 0.0265861037},     {30.0, 3.0, 0.2, 0.0, 0.0, 700.0, 0.00959155622},
            {30.0, 3.0, 0.2, 60.0, 90.0, 400.0, 0.0993231192},   {30.0, 3.0, 0.2, 60.0, 90.0, 420.0, 0.103261256},
            {30.0, 3.0, 0.2, 60.0, 90.0, 560.0, 0.0530700654},   {30.0, 3.0, 0.2, 60.0, 90.0, 700.0, 0.0200707109},
            {30.0, 3.0, 0.2, 80.0, 10.0, 400.0, 0.226807056},    {30.0, 3.0, 0.2, 80.0, 10.0, 420.0, 0.275292126},
            {30.0, 3.0, 0.2, 80.0, 10.0, 560.0, 0.290439756},    {30.0, 3.0, 0.2, 80.0, 10.0, 700.0, 0.177312956},
            {30.0, 3.0, 0.2, 40.0, 180.0, 400.0, 0.0745828961},  {30.0, 3.0, 0.2, 40.0, 180.0, 420.0, 0.0753639966},
            {30.0, 3.0, 0.2, 40.0, 180.0, 560.0, 0.0333978662},  {30.0, 3.0, 0.2, 40.0, 180.0, 700.0, 0.011606723},
            {30.0, 3.0, 0.2, 85.0, 0.0, 400.0, 0.223161541},     {30.0, 3.0, 0.2, 85.0, 0.0, 420.0, 0.287371924},
            {30.0, 3.0, 0.2, 85.0, 0.0, 560.0, 0.356089781},     {30.0, 3.0, 0.2, 85.0, 0.0, 700.0, 0.224826552},
            {5.0, 7.5, 0.8, 0.0, 0.0, 400.0, 0.0170529087},      {5.0, 7.5, 0.8, 0.0, 0.0, 420.0, 0.0188049109},
            {5.0, 7.5, 0.8, 0.0, 0.0, 560.0, 0.0132058392},      {5.0, 7.5, 0.8, 0.0, 0.0, 700.0, 0.00583630813},
            {5.0, 7.5, 0.8, 60.0, 90.0, 400.0, 0.0269919774},    {5.0, 7.5, 0.8, 60.0, 90.0, 420.0, 0.0319739191},
            {5.0, 7.5, 0.8, 60.0, 90.0, 560.0, 0.0346175092},    {5.0, 7.5, 0.8, 60.0, 90.0, 700.0, 0.0205929699},
            {5.0, 7.5, 0.8, 80.0, 10.0, 400.0, 0.0437570329},    {5.0, 7.5, 0.8, 80.0, 10.0, 420.0, 0.0737583608},
            {5.0, 7.5, 0.8, 80.0, 10.0, 560.0, 0.334065334},     {5.0, 7.5, 0.8, 80.0, 10.0, 700.0, 0.473046812},
            {5.0, 7.5, 0.8, 40.0, 180.0, 400.0, 0.0228330601},   {5.0, 7.5, 0.8, 40.0, 180.0, 420.0, 0.0258518718},
            {5.0, 7.5, 0.8, 40.0, 180.0, 560.0, 0.0226549069},   {5.0, 7.5, 0.8, 40.0, 180.0, 700.0, 0.0114074358},
            {5.0, 7.5, 0.8, 85.0, 0.0, 400.0, 0.0426034576},     {5.0, 7.5, 0.8, 85.0, 0.0, 420.0, 0.0799522633},
            {5.0, 7.5, 0.8, 85.0, 0.0, 560.0, 0.471082337},      {5.0, 7.5, 0.8, 85.0, 0.0, 700.0, 0.763958394},
            {75.0, 1.0, 0.0, 0.0, 0.0, 400.0, 0.0991950619},     {75.0, 1.0, 0.0, 0.0, 0.0, 420.0, 0.0943050696},
            {75.0, 1.0, 0.0, 0.0, 0.0, 560.0, 0.0338569253},     {75.0, 1.0, 0.0, 0.0, 0.0, 700.0, 0.0113830564},
            {75.0, 1.0, 0.0, 60.0, 90.0, 400.0, 0.124962892},    {75.0, 1.0, 0.0, 60.0, 90.0, 420.0, 0.122701759},
            {75.0, 1.0, 0.0, 60.0, 90.0, 560.0, 0.0499827898},   {75.0, 1.0, 0.0, 60.0, 90.0, 700.0, 0.0171938928},
            {75.0, 1.0, 0.0, 80.0, 10.0, 400.0, 0.183656819},    {75.0, 1.0, 0.0, 80.0, 10.0, 420.0, 0.193451351},
            {75.0, 1.0, 0.0, 80.0, 10.0, 560.0, 0.104147288},    {75.0, 1.0, 0.0, 80.0, 10.0, 700.0, 0.0406038344},
            {75.0, 1.0, 0.0, 40.0, 180.0, 400.0, 0.0979052709},  {75.0, 1.0, 0.0, 40.0, 180.0, 420.0, 0.0931581882},
            {75.0, 1.0, 0.0, 40.0, 180.0, 560.0, 0.033307579},   {75.0, 1.0, 0.0, 40.0, 180.0, 700.0, 0.0109725888},
            {75.0, 1.0, 0.0, 85.0, 0.0, 400.0, 0.186112322},     {75.0, 1.0, 0.0, 85.0, 0.0, 420.0, 0.206247939},
            {75.0, 1.0, 0.0, 85.0, 0.0, 560.0, 0.132538824},     {75.0, 1.0, 0.0, 85.0, 0.0, 700.0, 0.0549079446},
            {45.0, 10.0, 0.5, 0.0, 0.0, 400.0, 0.130844554},     {45.0, 10.0, 0.5, 0.0, 0.0, 420.0, 0.146427471},
            {45.0, 10.0, 0.5, 0.0, 0.0, 560.0, 0.136966794},     {45.0, 10.0, 0.5, 0.0, 0.0, 700.0, 0.0915621421},
            {45.0, 10.0, 0.5, 60.0, 90.0, 400.0, 0.135069214},   {45.0, 10.0, 0.5, 60.0, 90.0, 420.0, 0.148281117},
            {45.0, 10.0, 0.5, 60.0, 90.0, 560.0, 0.129206754},   {45.0, 10.0, 0.5, 60.0, 90.0, 700.0, 0.0809008929},
            {45.0, 10.0, 0.5, 80.0, 10.0, 400.0, 0.352909134},   {45.0, 10.0, 0.5, 80.0, 10.0, 420.0, 0.433903915},
            {45.0, 10.0, 0.5, 80.0, 10.0, 560.0, 0.590812789},   {45.0, 10.0, 0.5, 80.0, 10.0, 700.0, 0.48814906},
            {45.0, 10.0, 0.5, 40.0, 180.0, 400.0, 0.100280092},  {45.0, 10.0, 0.5, 40.0, 180.0, 420.0, 0.106061044},
            {45.0, 10.0, 0.5, 40.0, 180.0, 560.0, 0.0703306347}, {45.0, 10.0, 0.5, 40.0, 180.0, 700.0, 0.0409305105},
            {45.0, 10.0, 0.5, 85.0, 0.0, 400.0, 0.311887874},    {45.0, 10.0, 0.5, 85.0, 0.0, 420.0, 0.386989342},
            {45.0, 10.0, 0.5, 85.0, 0.0, 560.0, 0.543966662},    {45.0, 10.0, 0.5, 85.0, 0.0, 700.0, 0.476394954},
        };

        // Near the sun, gamma above it along its vertical
        struct SunNeighbourhood
        {
            double elevation, turbidity, albedo, gamma, wavelength, radiance;
        };
        constexpr SunNeighbourhood NearTheSun[] = {
            {30.0, 3.0, 0.2, 1.0, 480.0, 0.287451298},  {30.0, 3.0, 0.2, 1.0, 640.0, 0.18935376},
            {30.0, 3.0, 0.2, 3.0, 480.0, 0.268389284},  {30.0, 3.0, 0.2, 3.0, 640.0, 0.173654934},
            {30.0, 3.0, 0.2, 10.0, 480.0, 0.198743996}, {30.0, 3.0, 0.2, 10.0, 640.0, 0.114898426},
            {60.0, 6.0, 0.4, 1.0, 480.0, 0.579376848},  {60.0, 6.0, 0.4, 1.0, 640.0, 0.413702574},
            {60.0, 6.0, 0.4, 3.0, 480.0, 0.552233339},  {60.0, 6.0, 0.4, 3.0, 640.0, 0.390682432},
            {60.0, 6.0, 0.4, 10.0, 480.0, 0.406456767}, {60.0, 6.0, 0.4, 10.0, 640.0, 0.270006095},
        };

        // The solar radiance at the disc's center (the limb darkening's polynomial at a cosine of 1)
        struct SolarRadiance
        {
            double elevation, turbidity, wavelength, radiance;
        };
        constexpr SolarRadiance SolarRadiances[] = {
            {30.0, 3.0, 360.0, 2915.01255},  {30.0, 3.0, 440.0, 13490.5086},  {30.0, 3.0, 560.0, 18982.327},
            {30.0, 3.0, 680.0, 18390.2578},  {5.0, 7.5, 360.0, 2.91130621},   {5.0, 7.5, 440.0, 199.924238},
            {5.0, 7.5, 560.0, 1190.37808},   {5.0, 7.5, 680.0, 2473.78718},   {75.0, 1.0, 360.0, 5981.30702},
            {75.0, 1.0, 440.0, 19248.5515},  {75.0, 1.0, 560.0, 22491.596},   {75.0, 1.0, 680.0, 20318.8934},
            {45.0, 10.0, 360.0, 2821.56124}, {45.0, 10.0, 440.0, 9262.60464}, {45.0, 10.0, 560.0, 11259.0141},
            {45.0, 10.0, 680.0, 11420.5819},
        };

        // The sun's irradiance facing it: its radiance integrated over its disc (4000 rings)
        struct SunIrradiance
        {
            double elevation, turbidity, wavelength, irradiance;
        };
        constexpr SunIrradiance SunIrradiances[] = {
            {30.0, 3.0, 440.0, 0.63473514},   {30.0, 3.0, 560.0, 0.95213266}, {30.0, 3.0, 680.0, 0.959434074},
            {5.0, 7.5, 440.0, 0.00940653483}, {5.0, 7.5, 560.0, 0.059708056}, {5.0, 7.5, 680.0, 0.129059404},
        };

        // The sky's irradiance on a surface facing up (400 x 800 cells over the zenith angle and half the azimuths)
        struct SkyIrradiance
        {
            double elevation, turbidity, albedo, wavelength, irradiance;
        };
        constexpr SkyIrradiance SkyIrradiances[] = {
            {30.0, 3.0, 0.2, 440.0, 0.340138168},
            {30.0, 3.0, 0.2, 560.0, 0.192499928},
            {5.0, 7.5, 0.8, 440.0, 0.107393381},
            {5.0, 7.5, 0.8, 560.0, 0.113325574},
        };

        [[nodiscard]] Float radians(const double degrees)
        {
            return static_cast<Float>(degrees * std::numbers::pi / 180.0);
        }

        [[nodiscard]] std::array<double, sky::HosekWilkieBands> albedoOf(const double albedo)
        {
            std::array<double, sky::HosekWilkieBands> bands{};
            bands.fill(albedo);
            return bands;
        }

        // A unit direction at the zenith angle and the azimuth from the sun's (radians; the sun towards -z)
        [[nodiscard]] Float4 direction(const Float theta, const Float phi)
        {
            return Float4(
                std::sin(theta) * std::sin(phi), std::cos(theta), -std::sin(theta) * std::cos(phi), Zero<Float>()
            );
        }

        [[nodiscard]] Float at(const HosekWilkieSky::BandBlocks& bands, const double wavelength)
        {
            return x1(HosekWilkieSky::spectrum(bands, Float8(static_cast<Float>(wavelength))));
        }

        void assertRelative(const double expected, const Float actual, const double tolerance, const wchar_t* message)
        {
            Assert::AreEqual(
                expected, static_cast<double>(actual), std::abs(expected) * tolerance, message, LINE_INFO()
            );
        }
    }

    TEST_CLASS(HosekWilkieSkyTest)
    {
    public:
        TEST_METHOD(skyRadiancesMatchTheReference)
        {
            for (const auto& c : SkyRadiances)
            {
                const HosekWilkieSky sky(radians(c.elevation), static_cast<Float>(c.turbidity), albedoOf(c.albedo));
                const auto bands = sky.radiance(direction(radians(c.theta), radians(c.phi)));
                assertRelative(c.radiance, at(bands, c.wavelength), 2e-3, L"sky radiance");
            }
        }

        TEST_METHOD(theSkyNearTheSunMatchesTheReference)
        {
            for (const auto& c : NearTheSun)
            {
                const HosekWilkieSky sky(radians(c.elevation), static_cast<Float>(c.turbidity), albedoOf(c.albedo));
                const auto bands = sky.radiance(direction(radians(90.0 - c.elevation - c.gamma), Zero<Float>()));
                assertRelative(c.radiance, at(bands, c.wavelength), 5e-3, L"circumsolar radiance");
            }
        }

        TEST_METHOD(solarRadiancesMatchTheReference)
        {
            for (const auto& c : SolarRadiances)
            {
                const auto band = static_cast<ASizeT>((c.wavelength - 320.0) / 40.0);
                auto darkening = 0.0;
                for (const auto coefficient : sky::HosekWilkieLimbDarkening[band])
                {
                    darkening += coefficient;
                }
                const auto radiance =
                    HosekWilkieSky::solarRadiance(
                        band, static_cast<Float>(c.turbidity), static_cast<double>(radians(c.elevation))
                    )
                    * darkening;
                Assert::AreEqual(c.radiance, radiance, std::abs(c.radiance) * 1e-5, L"solar radiance", LINE_INFO());
            }
        }

        TEST_METHOD(theSunsIrradianceIsItsRadianceOverItsDisc)
        {
            for (const auto& c : SunIrradiances)
            {
                const HosekWilkieSky sky(radians(c.elevation), static_cast<Float>(c.turbidity), albedoOf(0.0));
                const auto irradiance = x1(sky.sunSpectrum()->at(Float8(static_cast<Float>(c.wavelength))));
                assertRelative(c.irradiance, irradiance, 2e-3, L"sun irradiance");
            }
        }

        TEST_METHOD(theSkysIrradianceMatchesANumericIntegral)
        {
            for (const auto& c : SkyIrradiances)
            {
                const HosekWilkieSky sky(radians(c.elevation), static_cast<Float>(c.turbidity), albedoOf(c.albedo));
                assertRelative(c.irradiance, at(sky.skyIrradiance(), c.wavelength), 5e-3, L"sky irradiance");
            }
        }

        TEST_METHOD(theGroundReflectsTheSkyAndTheSunByItsAlbedo)
        {
            const auto elevation = radians(40.0);
            const HosekWilkieSky sky(elevation, static_cast<Float>(2.5), albedoOf(0.3));
            const auto below = sky.radiance(direction(radians(120.0), radians(30.0)));
            for (const auto wavelength : {400.0, 560.0, 700.0})
            {
                const auto light = at(sky.skyIrradiance(), wavelength) + at(sky.sunIrradiance(), wavelength);
                assertRelative(
                    static_cast<double>(light) * 0.3 / std::numbers::pi, at(below, wavelength), 1e-5, L"ground radiance"
                );
            }
            // the sun's irradiance on a surface facing up: facing it times the sine of its elevation
            const auto facing = x1(sky.sunSpectrum()->at(Float8(static_cast<Float>(560))));
            assertRelative(
                static_cast<double>(facing * std::sin(elevation)), at(sky.sunIrradiance(), 560.0), 1e-5,
                L"sun on the ground"
            );
        }

        TEST_METHOD(theSpectrumHoldsBeyondTheBands)
        {
            const HosekWilkieSky sky(radians(30.0), static_cast<Float>(3), albedoOf(0.2));
            const auto bands = sky.radiance(OneY<Float4>());
            Assert::AreEqual(at(bands, 720.0), at(bands, 780.0), L"held beyond 720 nm", LINE_INFO());
            Assert::AreEqual(at(bands, 320.0), at(bands, 300.0), L"held below 320 nm", LINE_INFO());
            const auto between = at(bands, 580.0);
            Assert::AreEqual(
                Half<Float>() * (at(bands, 560.0) + at(bands, 600.0)), between, between * static_cast<Float>(1e-5),
                L"linear between the bands", LINE_INFO()
            );
        }

        TEST_METHOD(theSunsDirectionFollowsItsElevation)
        {
            const auto elevation = radians(25.0);
            const HosekWilkieSky sky(elevation, static_cast<Float>(3), albedoOf(0.2));
            const auto sun = sky.sunDirection();
            Assert::AreEqual(Zero<Float>(), x(sun), L"x", LINE_INFO());
            Assert::AreEqual(std::sin(elevation), y(sun), static_cast<Float>(1e-6), L"y", LINE_INFO());
            Assert::AreEqual(-std::cos(elevation), z(sun), static_cast<Float>(1e-6), L"z", LINE_INFO());
            // out of the model's range: clamped
            const HosekWilkieSky below(radians(-10.0), One<Float>(), albedoOf(0.0));
            Assert::AreEqual(Zero<Float>(), below.elevation(), L"no twilight", LINE_INFO());
            const HosekWilkieSky hazy(elevation, static_cast<Float>(12), albedoOf(0.0));
            Assert::AreEqual(static_cast<Float>(10), hazy.turbidity(), L"turbidity at most 10", LINE_INFO());
        }
    };
}
