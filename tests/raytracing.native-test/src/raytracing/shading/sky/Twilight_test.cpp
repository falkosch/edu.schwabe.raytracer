#include "raytracing_tests.h"

#include <raytracing/shading/shaders/SkyShader.h>
#include <raytracing/shading/sky/Twilight.h>
#include <raytracing/shading/sky/sunlight.h>

#include <vectorization.h>

#include <cmath>
#include <numbers>
#include <utility>

namespace raytracer::test
{
    using sky::HosekWilkieSky;
    using sky::Twilight;

    TEST_CLASS (TwilightTest)
    {
        [[nodiscard]] static Float radians(const double degrees)
        {
            return static_cast<Float>(degrees * std::numbers::pi / 180.0);
        }

        [[nodiscard]] static const HosekWilkieSky& horizon()
        {
            static const auto sky = HosekWilkieSky(
                Zero<Float>(), static_cast<Float>(3), SkyShader::groundAlbedo(Float4(static_cast<Float>(0.2)))
            );
            return sky;
        }

        // Towards a height above the horizon and an azimuth from the sun (degrees)
        [[nodiscard]] static Float4 towards(const double height, const double azimuth)
        {
            return Float4(
                std::cos(radians(height)) * std::sin(radians(azimuth)), std::sin(radians(height)),
                -std::cos(radians(height)) * std::cos(radians(azimuth)), Zero<Float>()
            );
        }

        [[nodiscard]] static HosekWilkieSky::BandBlocks radiance(const Twilight& twilight, const Float4& direction)
        {
            const auto before = horizon().radiance(direction);
            const auto factors = twilight.above(direction);
            return {before[0] * factors[0], before[1] * factors[1]};
        }

        // cd / m^2
        [[nodiscard]] static double luminance(const HosekWilkieSky::BandBlocks& bands)
        {
            return static_cast<double>(HosekWilkieSky::luminanceOf(bands) * sky::skyExposure())
                * SkyShader::WhiteIlluminance / std::numbers::pi;
        }

    public:
        TEST_METHOD(atTheHorizonItIsTheModelsSky)
        {
            const auto twilight = Twilight(Zero<Float>(), horizon());
            for (const auto& direction : {towards(90, 0), towards(3, 10), towards(30, 170), towards(0, 90)})
            {
                const auto factors = twilight.above(direction);
                for (const auto& block : factors)
                {
                    Assert::IsTrue(allTrue(abs(block - One<Float8>()) < Float8(static_cast<Float>(1e-3))), L"all of it",
                                   LINE_INFO());
                }
            }
            Assert::IsTrue(allTrue(abs(twilight.ofGround()[0] - One<Float8>()) < Float8(static_cast<Float>(1e-3))),
                           L"the ground's", LINE_INFO());
        }

        // Patat et al. 2006 measured 11.84 magnitudes per square arcsecond in V at 5 degrees, 17.96 at 10, on Paranal,
        // where the air is a quarter thinner; 108000 cd / m^2 are magnitude 0
        TEST_METHOD(theZenithIsAsBrightAsMeasured)
        {
            constexpr auto SeaLevel = 1013.25 / 743.0;
            for (const auto& [degrees, magnitude] :
                 {std::pair{5.0, 11.84}, std::pair{7.0, 14.648}, std::pair{10.0, 18.005}})
            {
                const auto twilight = Twilight(radians(degrees), horizon());
                const auto expected = 108000.0 * std::pow(10.0, -0.4 * magnitude) * SeaLevel;
                const auto actual = luminance(radiance(twilight, towards(90, 0)));
                Assert::AreEqual(expected, actual, 0.15 * expected, L"cd / m^2", LINE_INFO());
            }
        }

        // The sky falls evenly, darker with every step, at sunset by less per degree than later
        TEST_METHOD(itDarkensWithEveryDegree)
        {
            auto before = luminance(radiance(Twilight(Zero<Float>(), horizon()), towards(90, 0)));
            for (auto degrees = 1.0; degrees < 31.0; degrees += 1.0)
            {
                const auto now = luminance(radiance(Twilight(radians(degrees), horizon()), towards(90, 0)));
                Assert::IsTrue(now < 0.75 * before && now > before / 6.0, L"by 0.3 to 2 magnitudes", LINE_INFO());
                before = now;
            }
        }

        // The blue hour's zenith, which the ozone makes, over an orange arch where the sun went down; the Earth's
        // shadow on the other side is the darkest part low in the sky
        TEST_METHOD(theZenithIsBlueOverAnOrangeArch)
        {
            const auto twilight = Twilight(radians(6.0), horizon());
            const auto zenith = SkyShader::displayRGB(radiance(twilight, towards(90, 0)));
            const auto arch = SkyShader::displayRGB(radiance(twilight, towards(4, 0)));
            Assert::IsTrue(
                z(zenith) > static_cast<Float>(1.4) * y(zenith) && z(zenith) > static_cast<Float>(1.4) * x(zenith),
                L"blue", LINE_INFO()
            );
            Assert::IsTrue(x(arch) > static_cast<Float>(1.2) * y(arch) && y(arch) > static_cast<Float>(1.5) * z(arch),
                           L"orange", LINE_INFO());
            const auto before = horizon().radiance(towards(90, 0));
            const auto sunset = SkyShader::displayRGB(before);
            Assert::IsTrue(
                z(zenith) / x(zenith) > static_cast<Float>(1.3) * z(sunset) / x(sunset), L"bluer than at sunset",
                LINE_INFO()
            );
            Assert::IsTrue(
                luminance(radiance(twilight, towards(5, 0))) > 4.0 * luminance(radiance(twilight, towards(5, 180))),
                L"the sun's side", LINE_INFO()
            );
        }

        // From 30 degrees on it stays the same, a millionth of the night's own light
        TEST_METHOD(theNightIsDark)
        {
            const auto night = Twilight(radians(50.0), horizon());
            Assert::AreEqual(Twilight::Deepest, night.depression(), L"the deepest", LINE_INFO());
            for (const auto& direction : {towards(90, 0), towards(1, 0), towards(10, 180)})
            {
                const auto actual = luminance(radiance(night, direction));
                Assert::IsTrue(actual > 0.0 && actual < 2e-7, L"cd / m^2", LINE_INFO());
            }
        }
    };
}
