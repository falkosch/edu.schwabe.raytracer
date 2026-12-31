#include "raytracing_tests.h"

#include <raytracing/shading/shaders/SkyShader.h>
#include <raytracing/shading/sky/airglow.h>
#include <raytracing/shading/sky/sunlight.h>

#include <vectorization.h>

#include <cmath>
#include <numbers>

namespace raytracer::test
{
    TEST_CLASS (AirglowTest)
    {
        [[nodiscard]] static Float sineOf(const double degrees)
        {
            return static_cast<Float>(std::sin(degrees * std::numbers::pi / 180.0));
        }

    public:
        // 22 magnitudes per square arcsecond are 1.7e-4 cd / m^2 (108000 at magnitude 0)
        TEST_METHOD(theZenithIsAsDarkAsAtADarkSite)
        {
            const auto candelas = static_cast<double>(sky::airglowLuminance(One<Float>(), static_cast<Float>(2)))
                * SkyShader::WhiteIlluminance / std::numbers::pi;
            Assert::AreEqual(1.72e-4, candelas, 1.5e-5, L"cd / m^2", LINE_INFO());
        }

        TEST_METHOD(itIsBrightestLowAboveTheHorizon)
        {
            for (const auto turbidity : {2.0, 3.0})
            {
                const auto at = [&](const double degrees)
                {
                    return sky::airglowLuminance(sineOf(degrees), static_cast<Float>(turbidity));
                };
                Assert::IsTrue(at(20.0) > static_cast<Float>(1.3) * at(90.0), L"brighter than the zenith", LINE_INFO());
                Assert::IsTrue(at(20.0) > at(2.0) && at(15.0) > at(0.0), L"the air takes it", LINE_INFO());
            }
        }

        // Redder than the Sun: more in the infrared, where hydroxyl glows; the luminance is its spectrum's
        TEST_METHOD(itIsStrongestInTheInfrared)
        {
            const auto turbidity = static_cast<Float>(3);
            const auto wavelengths = Float8(
                static_cast<Float>(450), static_cast<Float>(550), static_cast<Float>(650), static_cast<Float>(800),
                static_cast<Float>(900), static_cast<Float>(1000), static_cast<Float>(1100), static_cast<Float>(550)
            );
            const auto perSun =
                sky::airglow(One<Float>(), turbidity, wavelengths) / sky::sunlight(wavelengths);
            Assert::IsTrue(perSun[3] > Two<Float>() * perSun[1] && perSun[6] > perSun[3], L"per sunlight", LINE_INFO());
            const auto spectrum = sky::tabulatedLight(
                [&](const Float8& itsWavelengths) { return sky::airglow(sineOf(30.0), turbidity, itsWavelengths); }
            );
            const auto luminance = sky::luminanceOf(spectrum);
            Assert::AreEqual(luminance, sky::airglowLuminance(sineOf(30.0), turbidity),
                             static_cast<Float>(0.02) * luminance, L"its luminance", LINE_INFO());
        }
    };
}
