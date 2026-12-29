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
            const auto flow = static_cast<double>(t > air ? balance.rising : balance.sinking)
                * std::cbrt(std::abs(t - air)) * (air - t);
            return flow + static_cast<double>(power) + static_cast<double>(balance.conductance) * (balance.inside - t)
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
                        for (const auto upwards : floatArray({-1.0, 0.0, 1.0}))
                        {
                            auto balance = SurfaceBalance{
                                Air, static_cast<Float>(310), static_cast<Float>(2.8), conductance, emissivity
                            };
                            balance.setBuoyancy(upwards, One<Float>());
                            const auto kelvin = balance.temperature(power);
                            // (a hundredth of a kelvin's losses, or the last digits of large ones)
                            const auto slope = 4 * 5.670374e-8 * emissivity * std::pow(static_cast<double>(kelvin), 3)
                                + 2.8 + conductance;
                            Assert::AreEqual(
                                0.0, surplus(balance, power, kelvin), std::max(0.01 * slope, 1e-4 * std::abs(power)),
                                L"steady", LINE_INFO()
                            );
                        }
                    }
                }
            }
        }

        // Still air alone settles it too, however little it takes up
        TEST_METHOD(stillAirAloneSettlesIt)
        {
            for (const auto power : floatArray({-200.0, -1.0, 0.01, 1.0, 300.0}))
            {
                auto balance = SurfaceBalance{Air, Air};
                balance.setBuoyancy(Zero<Float>(), One<Float>());
                const auto kelvin = balance.temperature(power);
                Assert::AreEqual(
                    0.0, surplus(balance, power, kelvin), 0.01 * std::abs(power) + 1e-4, L"steady", LINE_INFO()
                );
            }
        }

        // By Walton's fits: warm air rises from a warm floor and stays below a warm ceiling, cold air the other way
        // round
        TEST_METHOD(stillAirTakesMoreFromAWarmFloorThanFromACeiling)
        {
            const auto flows = [](const double upwards)
            {
                auto balance = SurfaceBalance{};
                balance.setBuoyancy(static_cast<Float>(upwards), One<Float>());
                return Float2(balance.rising, balance.sinking);
            };
            constexpr auto Tolerance = static_cast<Float>(0.005);
            const auto floor = flows(1);
            const auto ceiling = flows(-1);
            const auto side = flows(0);
            Assert::AreEqual(static_cast<Float>(1.509), x(floor), Tolerance, L"a warm floor", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.760), y(floor), Tolerance, L"a cold floor", LINE_INFO());
            Assert::AreEqual(y(floor), x(ceiling), L"a warm ceiling", LINE_INFO());
            Assert::AreEqual(x(floor), y(ceiling), L"a cold ceiling", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.31), x(side), static_cast<Float>(0.01), L"a warm wall", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.31), y(side), static_cast<Float>(0.01), L"a cold wall", LINE_INFO());
            auto without = SurfaceBalance{};
            without.setBuoyancy(Half<Float>(), Zero<Float>());
            Assert::IsTrue(without.rising == Zero<Float>() && without.sinking == Zero<Float>(), L"no air", LINE_INFO());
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

        TEST_METHOD(theAirTakesItsPartOfTheLosses)
        {
            auto floor = SurfaceBalance{Air, Air, static_cast<Float>(2.8), Zero<Float>(), static_cast<Float>(0.9)};
            floor.setBuoyancy(One<Float>(), One<Float>());
            const auto black = SurfaceBalance{Air, Air, Zero<Float>(), Zero<Float>(), static_cast<Float>(0.9)};
            for (const auto difference : floatArray({-40.0, -5.0, 0.0, 5.0, 40.0}))
            {
                const auto kelvin = Air + difference;
                Assert::AreEqual(
                    floor.airLosses(kelvin) - black.airLosses(kelvin), floor.convected(kelvin),
                    static_cast<Float>(1e-4), L"without the radiation", LINE_INFO()
                );
            }
            Assert::IsTrue(floor.convected(Air + static_cast<Float>(40)) > floor.convected(Air - static_cast<Float>(40)),
                           L"a warm floor's air leaves, a cold one's stays", LINE_INFO());
        }
    };
}
