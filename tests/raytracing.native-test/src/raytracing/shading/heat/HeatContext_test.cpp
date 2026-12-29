#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/heat/HeatContext.h>

#include <vectorization.h>

#include <cmath>

namespace raytracer::test
{
    TEST_CLASS (HeatContextTest)
    {
        public
        :
        static constexpr auto Lanes = Float8::SIZE;

        // 8 to 14 micrometres, in nanometres
        static Float8 wavelengths()
        {
            alignas(YMM_ALIGNMENT) const auto values =
                floatArray({8000.0, 8800.0, 9600.0, 10000.0, 11000.0, 12000.0, 13000.0, 14000.0});
            return Float8{values.data()};
        }

        // The upward direction of the elevation in degrees
        static Float4 upward(const double degrees)
        {
            const auto angle = degrees * 3.14159265358979 / 180.0;
            return Float4(
                static_cast<Float>(std::cos(angle)), static_cast<Float>(std::sin(angle)), Zero<Float>(), Zero<Float>()
            );
        }

        TEST_METHOD(aBlackbodyFollowsPlancksLaw)
        {
            const auto lambdas = wavelengths();
            const auto heat = HeatContext(lambdas, HeatSurroundings());
            for (const auto kelvin : {150.0, 260.0, 300.0, 310.0, 1500.0})
            {
                const auto actual = heat.blackbody(static_cast<Float>(kelvin)).data;
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    const auto exponent = 1.438776877e7 / static_cast<double>(lambdas[lane]);
                    const auto expected = std::expm1(exponent / 300.0) / std::expm1(exponent / kelvin);
                    Assert::AreEqual(
                        static_cast<Float>(expected), actual[lane], static_cast<Float>(1e-5 * expected),
                        L"per a blackbody's of 300 K", LINE_INFO()
                    );
                }
            }
            Assert::IsTrue(
                allTrue(heat.blackbody(Zero<Float>()).data == Zero<Float8>()), L"absolute zero", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(heat.blackbody(NegativeOne<Float>()).data == Zero<Float8>()), L"below it", LINE_INFO()
            );
        }

        // What FLIR's cameras take off for the air on the way: 0.937 passes 100 m of air of 8.6 g of vapour per m^3
        TEST_METHOD(theAirTakesHeatOnItsWay)
        {
            auto surroundings = HeatSurroundings();
            const auto passed = [&](const double distance)
            {
                return HeatContext(wavelengths(), surroundings).passedByAir(static_cast<Float>(distance));
            };
            Assert::AreEqual(One<Float>(), passed(1000), L"a vacuum", LINE_INFO());
            surroundings.waterVapour = static_cast<Float>(8.6);
            Assert::AreEqual(One<Float>(), passed(0), L"no way", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.937), passed(100), static_cast<Float>(0.002), L"100 m", LINE_INFO());
            Assert::IsTrue(passed(1) > static_cast<Float>(0.99), L"across a room", LINE_INFO());
            auto before = One<Float>();
            for (const auto distance : {1.0, 10.0, 100.0, 1000.0, 10000.0, 100000.0})
            {
                const auto now = passed(distance);
                Assert::IsTrue(now <= before && now >= Zero<Float>(), L"less the farther", LINE_INFO());
                before = now;
            }
            surroundings.unitsPerMeter = static_cast<Float>(0.01);
            Assert::AreEqual(
                static_cast<Float>(0.937), passed(1), static_cast<Float>(0.002), L"in the scene's units", LINE_INFO()
            );
        }

        // Without an open sky everything around is as warm as the air
        TEST_METHOD(aRoomIsAsWarmAsItsAir)
        {
            const auto heat = HeatContext(wavelengths(), {static_cast<Float>(288), std::nullopt});
            const auto air = heat.blackbody(static_cast<Float>(288)).data;
            for (const auto degrees : {-60.0, 0.0, 10.0, 90.0})
            {
                Assert::IsTrue(
                    allTrue(heat.backgroundExcess(upward(degrees)).data == Zero<Float8>()), L"the air's", LINE_INFO()
                );
            }
            Assert::IsTrue(allTrue(heat.surroundings().data == air), L"the surroundings", LINE_INFO());
            Assert::IsTrue(
                allTrue(heat.excess(static_cast<Float>(288)).data == Zero<Float8>()), L"nothing above it", LINE_INFO()
            );
        }

        // The sky has its temperature at the zenith and grows warmer towards the horizon, where it is the air's
        TEST_METHOD(aClearSkyIsColdestAtTheZenith)
        {
            constexpr auto Air = static_cast<Float>(290);
            constexpr auto Sky = static_cast<Float>(230);
            const auto heat = HeatContext(wavelengths(), {Air, Sky});
            const auto air = heat.blackbody(Air).data;
            const auto zenith = heat.blackbody(Sky).data;
            const auto tolerance = Float8(static_cast<Float>(1e-4));
            Assert::IsTrue(
                allTrue(abs(heat.backgroundExcess(OneY<Float4>()).data + air - zenith) < tolerance), L"zenith",
                LINE_INFO()
            );
            auto warmer = zenith;
            for (const auto degrees : {60.0, 30.0, 10.0, 3.0})
            {
                const auto seen = heat.backgroundExcess(upward(degrees)).data + air;
                Assert::IsTrue(allTrue(seen > warmer), L"warmer lower down", LINE_INFO());
                Assert::IsTrue(allTrue(seen <= air), L"not above the air's", LINE_INFO());
                warmer = seen;
            }
            Assert::IsTrue(
                allTrue(abs(heat.backgroundExcess(upward(0.1)).data) < tolerance), L"horizon", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(heat.backgroundExcess(upward(-20.0)).data == Zero<Float8>()), L"the ground", LINE_INFO()
            );
        }

        // What the sky's air lets through is what it doesn't emit
        TEST_METHOD(theSunComesThroughWhatTheSkyDoesNotEmit)
        {
            constexpr auto Air = static_cast<Float>(290);
            const auto sun = HeatContext(wavelengths(), {Air, static_cast<Float>(230)});
            const auto air = sun.surroundings().data;
            for (const auto degrees : {90.0, 40.0, 10.0})
            {
                const auto direction = upward(degrees);
                const auto missing = -sun.backgroundExcess(direction).data / air;
                Assert::IsTrue(
                    allTrue(abs(sun.passedBySky(direction) - missing) < Float8(static_cast<Float>(1e-4))),
                    L"the rest of the sky's emissivity", LINE_INFO()
                );
            }
            Assert::IsTrue(
                allTrue(sun.passedBySky(upward(-5.0)) == Zero<Float8>()), L"nothing through the ground", LINE_INFO()
            );
            const auto room = HeatContext(wavelengths(), {Air, std::nullopt});
            Assert::IsTrue(allTrue(room.passedBySky(OneY<Float4>()) == One<Float8>()), L"no sky", LINE_INFO());
        }

        // A sky as warm as the air, or warmer, is the air's temperature all over
        TEST_METHOD(anOvercastSkyIsAsWarmAsTheAir)
        {
            constexpr auto Air = static_cast<Float>(290);
            for (const auto sky : floatArray({290.0, 300.0}))
            {
                const auto heat = HeatContext(wavelengths(), {Air, sky});
                Assert::IsTrue(
                    allTrue(
                        abs(heat.backgroundExcess(upward(80.0)).data)
                        < Float8(static_cast<Float>(1e-4))
                    ),
                    L"the air's", LINE_INFO()
                );
            }
        }
    };
}
