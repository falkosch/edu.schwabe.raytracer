#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/water/WaterWaves.h>

#include <cmath>
#include <limits>

namespace raytracer::test
{
    TEST_CLASS(WaterWavesTest)
    {
        static Float4 at(const Float x, const Float z)
        {
            return Float4(x, static_cast<Float>(7), z, One<Float>());
        }

        // The mean of the squares of a surface's slopes along x and z and of its heights over a wide place
        static Float4 meanSquares(const WaterWaves& waves, const Float width, const Float extent)
        {
            constexpr auto Side = 200;
            auto sum = Zero<Float4>();
            for (auto j = 0; j < Side; ++j)
            {
                for (auto i = 0; i < Side; ++i)
                {
                    // (not on a grid, which waves of its spacing would fit)
                    const auto x = extent * (static_cast<Float>(i) / Side + static_cast<Float>(0.618) * (j % 7));
                    const auto z = extent * (static_cast<Float>(j) / Side + static_cast<Float>(0.414) * (i % 5));
                    const auto value = waves.at(at(x, z), width);
                    sum += value * value;
                }
            }
            return sum / Float4(static_cast<Float>(Side * Side));
        }

    public:
        TEST_METHOD(theSlopeIsTheHeights)
        {
            WaveConditions conditions;
            conditions.fetch = static_cast<Float>(30);
            const auto waves = WaterWaves(conditions);
            // (a width that leaves out the ripples, which are finer than the differences)
            const auto width = static_cast<Float>(0.05);
            const auto step = static_cast<Float>(2e-3);
            for (const auto& place : {at(0, 0), at(static_cast<Float>(1.3), static_cast<Float>(-0.7)), at(9, 4)})
            {
                const auto value = waves.at(place, width);
                const auto difference = [&](const Float4& offset)
                {
                    return (w(waves.at(place + offset, width)) - w(waves.at(place - offset, width)))
                        / (Two<Float>() * step);
                };
                Assert::AreEqual(difference(OneX<Float4>() * Float4(step)), x(value), static_cast<Float>(2e-3),
                                 L"along x", LINE_INFO());
                Assert::AreEqual(difference(OneZ<Float4>() * Float4(step)), z(value), static_cast<Float>(2e-3),
                                 L"along z", LINE_INFO());
            }
        }

        // What a ray sees of the slopes and what it doesn't are together the same at every width
        TEST_METHOD(whatIsHiddenIsKnown)
        {
            WaveConditions conditions;
            conditions.fetch = static_cast<Float>(200);
            const auto waves = WaterWaves(conditions);
            Assert::AreEqual(Zero<Float>(), waves.hiddenSlopes(Zero<Float>()), L"nothing", LINE_INFO());
            const auto all = waves.hiddenSlopes(static_cast<Float>(1e6));
            auto before = Zero<Float>();
            for (const auto width : floatArray({0.0, 0.01, 0.05, 0.3, 2.0, 50.0}))
            {
                const auto squares = meanSquares(waves, width, static_cast<Float>(60));
                const auto hidden = waves.hiddenSlopes(width);
                Assert::AreEqual(all, x(squares) + z(squares) + hidden, static_cast<Float>(0.06) * all, L"together",
                                 LINE_INFO());
                Assert::IsTrue(hidden >= before, L"more with the width", LINE_INFO());
                before = hidden;
            }
            Assert::AreEqual(all, before, static_cast<Float>(1e-6), L"all", LINE_INFO());
        }

        TEST_METHOD(theyRunWithTheWind)
        {
            WaveConditions conditions;
            conditions.wind = static_cast<Float>(8);
            const auto fromWest = meanSquares(WaterWaves(conditions), Zero<Float>(), static_cast<Float>(300));
            Assert::IsTrue(x(fromWest) > static_cast<Float>(1.1) * z(fromWest), L"along x", LINE_INFO());
            conditions.direction = Zero<Float>();
            const auto fromNorth = meanSquares(WaterWaves(conditions), Zero<Float>(), static_cast<Float>(300));
            Assert::IsTrue(z(fromNorth) > static_cast<Float>(1.1) * x(fromNorth), L"along z", LINE_INFO());

            // the long ones, which alone are left at a width, come from where the wind does: a second later their
            // heights are those that were upwind
            constexpr auto Width = static_cast<Float>(20);
            const auto now = WaterWaves(conditions);
            conditions.time = One<Float>();
            const auto later = WaterWaves(conditions);
            auto with = Zero<Float>();
            auto against = Zero<Float>();
            for (auto index = 0; index < 400; ++index)
            {
                const auto place = at(static_cast<Float>(index * 37 % 1000), static_cast<Float>(index * 91 % 1300));
                const auto way = OneZ<Float4>() * Float4(static_cast<Float>(9));
                const auto height = w(later.at(place, Width));
                const auto upwind = height - w(now.at(place - way, Width));
                const auto downwind = height - w(now.at(place + way, Width));
                with += upwind * upwind;
                against += downwind * downwind;
            }
            Assert::IsTrue(with < static_cast<Float>(0.3) * against, L"southwards", LINE_INFO());
        }

        TEST_METHOD(aSceneInCentimetres)
        {
            WaveConditions conditions;
            conditions.fetch = static_cast<Float>(100);
            const auto metres = WaterWaves(conditions);
            const auto hundred = static_cast<Float>(100);
            conditions.unitsPerMeter = hundred;
            const auto centimetres = WaterWaves(conditions);
            Assert::AreEqual(hundred * metres.significantHeight(), centimetres.significantHeight(),
                             static_cast<Float>(1e-3), L"their height", LINE_INFO());
            const auto width = static_cast<Float>(0.02);
            const auto one = metres.at(at(static_cast<Float>(0.3), static_cast<Float>(0.4)), width);
            const auto same = centimetres.at(at(static_cast<Float>(30), static_cast<Float>(40)), hundred * width);
            Assert::AreEqual(x(one), x(same), static_cast<Float>(1e-3), L"the same slope", LINE_INFO());
            Assert::AreEqual(hundred * w(one), w(same), static_cast<Float>(1e-2), L"the same height", LINE_INFO());
        }

        TEST_METHOD(stillWaterIsFlat)
        {
            WaveConditions conditions;
            conditions.wind = Zero<Float>();
            const auto waves = WaterWaves(conditions);
            Assert::IsTrue(allTrue(waves.at(at(3, 4), Zero<Float>()) == Zero<Float4>()), L"flat", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), waves.hiddenSlopes(One<Float>()), L"nothing hidden", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), waves.significantHeight(), L"no height", LINE_INFO());
        }
    };
}
