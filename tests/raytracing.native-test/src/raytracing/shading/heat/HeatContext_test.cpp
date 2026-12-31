#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/heat/CloudWarmth.h>
#include <raytracing/shading/heat/HeatContext.h>
#include <raytracing/shading/sky/Heavens.h>
#include <raytracing/shading/sky/clouds/CloudLayer.h>

#include <vectorization.h>

#include <cmath>
#include <memory>
#include <vector>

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

        // Low thick clouds are nearly as warm as the ground's air, high thin ones hide a part of the cold sky; a map of
        // them stands for the rays that gather what a surface gets
        TEST_METHOD(cloudsShineByTheirHeight)
        {
            auto surroundings = HeatSurroundings();
            surroundings.sky = static_cast<Float>(253.15);
            const auto clear = HeatContext(wavelengths(), surroundings);
            const auto under = [&](const sky::CloudKind kind, const Float height)
            {
                sky::CloudLayerParameters parameters;
                parameters.kind = kind;
                parameters.cover = One<Float>();
                parameters.height = height;
                parameters.distance = isThin(kind) ? static_cast<Float>(1500) : static_cast<Float>(25);
                static const auto Noises = std::make_shared<const sky::CloudNoises>(One<UInt_32>());
                const auto warmth = std::make_shared<const CloudWarmth>(std::make_shared<const sky::Clouds>(
                    std::vector{std::make_shared<const sky::CloudLayer>(parameters, Noises)}, sky::CloudSurroundings()
                ));
                warmth->prepare();
                auto clouded = surroundings;
                clouded.clouds = warmth;
                return HeatContext(wavelengths(), clouded);
            };
            constexpr auto Lane = 3;
            const auto low = under(sky::CloudKind::Stratocumulus, static_cast<Float>(800));
            const auto higher = under(sky::CloudKind::Stratocumulus, static_cast<Float>(3000));
            const auto veils = under(sky::CloudKind::Cirrus, static_cast<Float>(9000));
            for (const auto degrees : {20.0, 50.0, 85.0})
            {
                const auto direction = upward(degrees);
                const auto at = [&](const HeatContext& heat, const bool gathers)
                {
                    return heat.backgroundExcess(direction, static_cast<Float>(0.02), gathers).data[Lane];
                };
                const auto ofSky = at(clear, false);
                Assert::IsTrue(ofSky < at(veils, false) && at(veils, false) < at(low, false), L"thin", LINE_INFO());
                Assert::IsTrue(at(higher, false) < at(low, false), L"the higher the colder", LINE_INFO());
                // 800 m up it is 5 K colder at the base, up to 10 at the top
                const auto warmest = clear.excess(surroundings.air - static_cast<Float>(5.2)).data[Lane];
                Assert::IsTrue(at(low, false) > Half<Float>() * ofSky && at(low, false) < Half<Float>() * warmest,
                               L"nearly as warm as the air", LINE_INFO());
                Assert::AreEqual(at(low, false), at(low, true), static_cast<Float>(0.25) * -ofSky, L"the map",
                                 LINE_INFO());
            }
            Assert::IsTrue(allTrue(low.backgroundExcess(upward(-5.0)).data == Zero<Float8>()), L"the ground",
                           LINE_INFO());
        }

        // From above they hide the warm ground: a surface below them and what the background has there
        TEST_METHOD(cloudsHideTheGroundFromAbove)
        {
            sky::CloudLayerParameters parameters;
            parameters.kind = sky::CloudKind::Stratocumulus;
            parameters.cover = One<Float>();
            parameters.height = static_cast<Float>(3000);
            const auto noises = std::make_shared<const sky::CloudNoises>(One<UInt_32>());
            auto surroundings = HeatSurroundings();
            surroundings.sky = static_cast<Float>(253.15);
            const auto clear = HeatContext(wavelengths(), surroundings);
            surroundings.clouds = std::make_shared<const CloudWarmth>(std::make_shared<const sky::Clouds>(
                std::vector{std::make_shared<const sky::CloudLayer>(parameters, noises)}, sky::CloudSurroundings()
            ));
            const auto heat = HeatContext(wavelengths(), surroundings);
            constexpr auto Lane = 3;
            const auto from = OneY<Float4>() * Float4(static_cast<Float>(6000));
            const auto down = -OneY<Float4>();
            const auto seen = heat.backgroundExcess(down, Zero<Float>(), false, from).data[Lane];
            // 20 to 27 K colder than the air at the ground
            const auto coldest = clear.excess(surroundings.air - static_cast<Float>(27)).data[Lane];
            const auto warmest = clear.excess(surroundings.air - static_cast<Float>(19)).data[Lane];
            Assert::IsTrue(seen > coldest && seen < Half<Float>() * warmest, L"as cold as they are", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), clear.backgroundExcess(down, Zero<Float>(), false, from).data[Lane],
                             L"the ground without them", LINE_INFO());

            const auto toGround = heat.veil(sky::AirPath(down, from, static_cast<Float>(5990)), Zero<Float>());
            Assert::IsTrue(toGround.passed < static_cast<Float>(0.2), L"hidden", LINE_INFO());
            Assert::AreEqual(seen, toGround.light.data[Lane], static_cast<Float>(-0.01) * seen, L"the same clouds",
                             LINE_INFO());
            const auto toTheirTop = heat.veil(sky::AirPath(down, from, static_cast<Float>(1000)), Zero<Float>());
            Assert::AreEqual(One<Float>(), toTheirTop.passed, L"nothing before them", LINE_INFO());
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
        // Space has no air: as cold all around, below too, and a sun comes through as it is
        TEST_METHOD(spaceIsColdAllAround)
        {
            HeatSurroundings surroundings;
            surroundings.air = static_cast<Float>(280);
            surroundings.sky = static_cast<Float>(2.7);
            surroundings.withoutAir = true;
            const auto heat = HeatContext(wavelengths(), surroundings);
            for (const auto& direction : {OneY<Float4>(), OneX<Float4>(), -OneY<Float4>()})
            {
                const auto seen = heat.surroundings().data + heat.backgroundExcess(direction).data;
                Assert::IsTrue(allTrue(abs(seen) <= heat.surroundings().data * Float8(static_cast<Float>(1e-6))),
                               L"dark", LINE_INFO());
                Assert::IsTrue(allTrue(heat.passedBySky(direction) == One<Float8>()), L"all of it", LINE_INFO());
            }
        }

        // A moon at the zenith shines through what the air lets through, before space with all of its heat
        TEST_METHOD(moonsShineByTheirHeat)
        {
            constexpr auto Radius = static_cast<Float>(0.0045);
            HeatSurroundings surroundings;
            surroundings.air = static_cast<Float>(290);
            surroundings.sky = static_cast<Float>(230);
            std::vector<sky::CelestialBody> bodies;
            bodies.emplace_back(
                sky::BodyLook(), std::make_shared<const WispNoise>(One<UInt_32>()), OneY<Float4>(), Radius,
                Identity<MFloat4x4>(), std::vector<sky::BodyLight>{{-OneY<Float4>(), nullptr}}, One<Float>()
            );
            surroundings.heavens = std::make_shared<const sky::Heavens>(std::nullopt, bodies);
            const auto heat = bodies.front().heat(OneY<Float4>(), Zero<Float>());
            const auto check = [&](const wchar_t* const message)
            {
                const auto context = HeatContext(wavelengths(), surroundings);
                auto without = surroundings;
                without.heavens = nullptr;
                const auto clear = HeatContext(wavelengths(), without);
                const auto expected = clear.backgroundExcess(OneY<Float4>()).data
                    + context.blackbody(heat.surface).data * Float8(heat.surfaceShare)
                        * context.passedBySky(OneY<Float4>());
                Assert::IsTrue(
                    allTrue(abs(context.backgroundExcess(OneY<Float4>()).data - expected)
                            < Float8(static_cast<Float>(1e-4))),
                    message, LINE_INFO()
                );
                Assert::IsTrue(
                    allTrue(context.backgroundExcess(upward(80.0)).data == clear.backgroundExcess(upward(80.0)).data),
                    L"beside it", LINE_INFO()
                );
            };
            check(L"through the air");
            surroundings.sky = static_cast<Float>(2.7);
            surroundings.withoutAir = true;
            check(L"in space");
        }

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
