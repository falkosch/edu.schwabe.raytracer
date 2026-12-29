#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/heat/SurfaceBalance.h>

#include <vectorization.h>

#include <cmath>

namespace raytracer::test
{
    TEST_CLASS (SurfaceBalanceTest)
    {
        public
        :
        static constexpr auto Air = static_cast<Float>(290);

        // What the surface loses at the temperature less what it takes up (W / m^2), in double precision
        static double surplus(const SurfaceBalance& balance, const Float power, const Float kelvin)
        {
            constexpr auto StefanBoltzmann = 5.670374e-8;
            const auto t = static_cast<double>(kelvin);
            const auto air = static_cast<double>(balance.air);
            return static_cast<double>(power) + static_cast<double>(balance.conductance) * (balance.inside - t)
                + static_cast<double>(balance.convection) * (air - t)
                + static_cast<double>(balance.emissivity) * StefanBoltzmann * (std::pow(air, 4) - std::pow(t, 4));
        }

        TEST_METHOD(losesWhatItTakesUp)
        {
            for (const auto power : floatArray({-60.0, -5.0, 0.5, 100.0, 1000.0, 50000.0, 1e7}))
            {
                for (const auto emissivity : floatArray({0.05, 0.95}))
                {
                    for (const auto conductance : floatArray({0.0, 3.0, 100.0}))
                    {
                        const auto balance = SurfaceBalance{
                            Air, static_cast<Float>(310), static_cast<Float>(2.8), conductance, emissivity
                        };
                        const auto kelvin = balance.temperature(power);
                        // (a hundredth of a kelvin's losses, or the last digits of large ones)
                        const auto slope = 4 * 5.670374e-8 * emissivity * std::pow(static_cast<double>(kelvin), 3) + 2.8
                            + conductance;
                        Assert::AreEqual(
                            0.0, surplus(balance, power, kelvin), std::max(0.01 * slope, 1e-4 * std::abs(power)),
                            L"steady", LINE_INFO()
                        );
                    }
                }
            }
        }

        TEST_METHOD(isExactlyTheAirsWhereNothingDrivesIt)
        {
            const auto balance = SurfaceBalance{Air, Air, static_cast<Float>(2.8), Two<Float>(), One<Float>()};
            Assert::AreEqual(Air, balance.temperature(Zero<Float>()), L"the air's", LINE_INFO());
            const auto isolated = SurfaceBalance{Air, Air, Zero<Float>(), Zero<Float>(), Zero<Float>()};
            Assert::AreEqual(Air, isolated.temperature(One<Float>()), L"nowhere to lose it: left alone", LINE_INFO());
        }

        // Asphalt in the sun gets tens of kelvins warmer than the air, less so in the wind, and polished metal more
        TEST_METHOD(windAndEmissivityCool)
        {
            constexpr auto Sun = static_cast<Float>(800);
            const auto warmer = [](const Float convection, const Float emissivity)
            {
                return SurfaceBalance{Air, Air, convection, Zero<Float>(), emissivity}.temperature(Sun) - Air;
            };
            const auto still = warmer(static_cast<Float>(2.8), static_cast<Float>(0.95));
            Assert::IsTrue(still > static_cast<Float>(60) && still < static_cast<Float>(90), L"still air", LINE_INFO());
            Assert::IsTrue(warmer(static_cast<Float>(17.8), static_cast<Float>(0.95)) < Half<Float>() * still,
                           L"5 m/s of wind", LINE_INFO());
            Assert::IsTrue(warmer(static_cast<Float>(2.8), static_cast<Float>(0.05)) > Two<Float>() * still,
                           L"metal keeps it", LINE_INFO());
        }

        TEST_METHOD(liesBetweenInsideAndAir)
        {
            constexpr auto Inside = static_cast<Float>(350);
            auto before = Air;
            for (const auto conductance : floatArray({0.3, 3.0, 20.0, 100.0, 10000.0}))
            {
                const auto kelvin = SurfaceBalance{
                    Air, Inside, static_cast<Float>(2.8), conductance, static_cast<Float>(0.9)
                }.temperature(Zero<Float>());
                Assert::IsTrue(kelvin > before && kelvin < Inside, L"warmer the more passes", LINE_INFO());
                before = kelvin;
            }
            Assert::AreEqual(Inside, before, Half<Float>(), L"the inside's", LINE_INFO());
        }

        TEST_METHOD(radiatesTheRestOfWhatTheAirTakes)
        {
            const auto still = SurfaceBalance{Air, Air, static_cast<Float>(2.8), Zero<Float>(), One<Float>()};
            Assert::AreEqual(
                static_cast<Float>(0.664), still.radiatedShare(Air), static_cast<Float>(0.002), L"two thirds",
                LINE_INFO()
            );
            const auto vacuum = SurfaceBalance{Air, Air, Zero<Float>(), Zero<Float>(), Half<Float>()};
            Assert::AreEqual(One<Float>(), vacuum.radiatedShare(Air), L"no air: all", LINE_INFO());
            const auto mirror = SurfaceBalance{Air, Air, Zero<Float>(), Zero<Float>(), Zero<Float>()};
            Assert::AreEqual(Zero<Float>(), mirror.radiatedShare(Air), L"no emissivity: none", LINE_INFO());
        }
    };
}
