#include "raytracing_tests.h"

#include <raytracing/shading/sky/clouds/Precipitation.h>

#include <cmath>

namespace raytracer::test
{
    using sky::Precipitation;

    TEST_CLASS(PrecipitationTest)
    {
    public:
        TEST_METHOD(nothingFallsWithoutARateOrFromTheGround)
        {
            for (const auto& none : {
                     Precipitation(),
                     Precipitation(Precipitation::Kind::Rain, Zero<Float>(), static_cast<Float>(1000), One<Float>()),
                     Precipitation(Precipitation::Kind::Snow, One<Float>(), Zero<Float>(), One<Float>())
                 })
            {
                Assert::AreEqual(Zero<Float>(), none.reach(), L"reach", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), none.most(), L"extinction", LINE_INFO());
            }
        }

        // Marshall and Palmer's drops: 0.36 per km at 1 mm/h, 1.6 at 10; Kessler's evaporation: 1 mm/h loses about half
        // of its amount (the light it takes a third) over the first km
        TEST_METHOD(rainTakesLightAndDriesUpByItsRate)
        {
            const auto rainOf = [](const double rate)
            {
                return Precipitation(
                    Precipitation::Kind::Rain, static_cast<Float>(rate), static_cast<Float>(3000), Zero<Float>()
                );
            };
            const auto light = rainOf(1.0);
            const auto heavy = rainOf(10.0);
            const auto drizzle = rainOf(0.1);
            constexpr auto PerKilometre = static_cast<Float>(1000);
            Assert::AreEqual(static_cast<Float>(0.365), light.most() * PerKilometre, static_cast<Float>(0.001),
                             L"1 mm/h", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.56), heavy.most() * PerKilometre, static_cast<Float>(0.02),
                             L"10 mm/h", LINE_INFO());
            const auto left = x1(light.left(Float8(static_cast<Float>(1000))));
            Assert::AreEqual(static_cast<Float>(0.6), left, static_cast<Float>(0.05), L"after a km", LINE_INFO());
            Assert::AreEqual(One<Float>(), x1(light.left(Zero<Float8>())), L"at the base", LINE_INFO());

            Assert::AreEqual(static_cast<Float>(3000), heavy.reach(), L"to the ground", LINE_INFO());
            Assert::IsTrue(
                drizzle.reach() > static_cast<Float>(900) && drizzle.reach() < static_cast<Float>(1500), L"virga",
                LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), x1(drizzle.left(Float8(drizzle.reach()))), static_cast<Float>(1e-4),
                             L"gone there", LINE_INFO());
        }

        // The slower it falls the farther the clouds get ahead of it, on a curve
        TEST_METHOD(hangsBehindTheWind)
        {
            const auto behind = [](const Precipitation::Kind kind, const Float wind, const Float depth)
            {
                return x1(Precipitation(kind, One<Float>(), static_cast<Float>(8000), wind).behind(Float8(depth)));
            };
            const auto wind = static_cast<Float>(20);
            const auto km = static_cast<Float>(1000);
            const auto rain = behind(Precipitation::Kind::Rain, wind, km);
            const auto crystals = behind(Precipitation::Kind::Crystals, wind, km);
            Assert::AreEqual(static_cast<Float>(208), rain, static_cast<Float>(1), L"rain", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1786), crystals, static_cast<Float>(2), L"ice", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(4) * rain, behind(Precipitation::Kind::Rain, wind, Two<Float>() * km),
                             static_cast<Float>(1), L"twice as deep", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), behind(Precipitation::Kind::Rain, Zero<Float>(), km), L"calm", LINE_INFO());
        }
    };
}
