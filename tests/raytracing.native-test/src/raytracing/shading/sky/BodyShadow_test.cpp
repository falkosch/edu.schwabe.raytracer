#include "raytracing_tests.h"

#include <raytracing/shading/sky/BodyShadow.h>

#include <array>
#include <cmath>

namespace raytracer::test
{
    TEST_CLASS(BodyShadowTest)
    {
        // The Moon behind the Earth, the Sun beyond it (towards +z): lengths in the Moon's radii
        static constexpr auto MoonRadius = 1737.4;
        static constexpr auto Distance = 384400.0;
        static constexpr auto SunRadius = 0.00465;

        [[nodiscard]] static sky::BodyShadow earth(const bool air)
        {
            return {
                Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(Distance / MoonRadius), Zero<Float>()),
                static_cast<Float>(6371.0 / MoonRadius), air ? static_cast<Float>(0.00126) : Zero<Float>()
            };
        }

        // The light at a point that sees the middles of the Sun and the Earth an angle apart (radians)
        [[nodiscard]] static Float8
        lightAt(const sky::BodyShadow& shadow, const double apart, const Float8& wavelengths)
        {
            const auto point =
                Float4(static_cast<Float>(apart * Distance / MoonRadius), Zero<Float>(), Zero<Float>(), Zero<Float>());
            return shadow.lightAt(
                point, OneZ<Float4>(), static_cast<Float>(SunRadius), static_cast<Float>(1e-3), wavelengths
            );
        }

    public:
        // Without air: none in the umbra, all beside the penumbra, half where the Sun's middle meets the Earth's edge
        TEST_METHOD(aBallsShadow)
        {
            const auto rock = earth(false);
            const auto size = 6371.0 / Distance;
            const auto at = [&](const double apart)
            {
                return x1(lightAt(rock, apart, Float8(static_cast<Float>(550))));
            };
            Assert::AreEqual(Zero<Float>(), at(0.0), L"in its middle", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), at(size - 1.01 * SunRadius), L"the umbra", LINE_INFO());
            // (and 1 / (3 pi R) more, as the Earth's edge bends away: R its radius in the Sun's as seen from there)
            Assert::AreEqual(static_cast<Float>(0.5298), at(size), static_cast<Float>(1e-3), L"half", LINE_INFO());
            Assert::AreEqual(One<Float>(), at(size + 1.01 * SunRadius), L"beside it", LINE_INFO());
            // what lies before the Earth has none
            const auto before = rock.lightAt(
                rock.center * Two<Float4>(), OneZ<Float4>(), static_cast<Float>(SunRadius), Zero<Float>(),
                Float8(static_cast<Float>(550))
            );
            Assert::IsTrue(allTrue(before == One<Float8>()), L"towards the light", LINE_INFO());
        }

        // The light that the Earth's air bends into its shadow, against Mallama 2022, table B.1: magnitudes lost in
        // green, red and the near infrared at places from the shadow's middle to its edge
        TEST_METHOD(theEclipsedMoonsLight)
        {
            struct Place
            {
                // The share of the way from the penumbra's edge to the middle
                double inwards;
                std::array<double, 3> magnitudes;
            };
            constexpr std::array<Place, 4> Places{{
                {1.0, {15.44, 11.02, 8.02}}, {0.796, {13.52, 10.29, 7.91}}, {0.653, {11.29, 9.13, 7.51}},
                {0.551, {9.47, 8.08, 6.97}}
            }};
            const auto wavelengths = Float8(
                static_cast<Float>(545), static_cast<Float>(640), static_cast<Float>(780), static_cast<Float>(440),
                static_cast<Float>(545), static_cast<Float>(545), static_cast<Float>(545), static_cast<Float>(545)
            );
            for (const auto& [inwards, magnitudes] : Places)
            {
                const auto light =
                    lightAt(earth(true), (1.0 - inwards) * (6371.0 / Distance + SunRadius), wavelengths);
                for (auto band = 0; band < 3; ++band)
                {
                    const auto lost = -2.5 * std::log10(static_cast<double>(light[band]));
                    Assert::AreEqual(
                        magnitudes[band], lost, 1.2,
                        std::format(L"{} at {}: {} for {}", band, inwards, lost, magnitudes[band]).c_str(), LINE_INFO()
                    );
                }
                Assert::IsTrue(x4(light) < x1(light) && x1(light) < x2(light), L"red", LINE_INFO());
            }
            // (blue: 22.24 by the table, whose band is broad, and darker at a wavelength of its middle)
            const auto blue = -2.5 * std::log10(static_cast<double>(x4(lightAt(earth(true), 0.0, wavelengths))));
            Assert::AreEqual(25.5, blue, 1.5, L"blue in the middle", LINE_INFO());
        }

        // The light never grows on the way into the shadow and has no step
        TEST_METHOD(itsLightFallsEvenly)
        {
            const auto shadow = earth(true);
            const auto edge = 6371.0 / Distance + 1.2 * SunRadius;
            auto last = One<Float>();
            constexpr auto Steps = 400;
            for (auto step = 0; step <= Steps; ++step)
            {
                const auto light =
                    x1(lightAt(shadow, edge * (Steps - step) / Steps, Float8(static_cast<Float>(640))));
                Assert::IsTrue(light <= last + static_cast<Float>(1e-4), std::to_wstring(step).c_str(), LINE_INFO());
                Assert::IsTrue(last - light < static_cast<Float>(0.03), std::to_wstring(step).c_str(), LINE_INFO());
                last = light;
            }
        }

        TEST_METHOD(whetherItReachesABody)
        {
            const auto shadow = earth(true);
            const auto angle = static_cast<Float>(SunRadius);
            Assert::IsTrue(shadow.reaches(OneZ<Float4>(), angle, One<Float>()), L"behind it", LINE_INFO());
            Assert::IsFalse(shadow.reaches(-OneZ<Float4>(), angle, One<Float>()), L"before it", LINE_INFO());
            const auto turned = [](const double degrees)
            {
                const auto turn = degrees * 0.017453292519943295;
                return Float4(
                    static_cast<Float>(std::sin(turn)), Zero<Float>(), static_cast<Float>(std::cos(turn)), Zero<Float>()
                );
            };
            // (the penumbra's edge plus the Moon's radius: 1.475 degrees)
            Assert::IsTrue(shadow.reaches(turned(1.45), angle, One<Float>()), L"grazes it", LINE_INFO());
            Assert::IsFalse(shadow.reaches(turned(1.5), angle, One<Float>()), L"beside it", LINE_INFO());
        }
    };
}
