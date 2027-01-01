#include "fog_test_scenes.h"

#include <raytracing/shading/fog/WispNoise.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test
{
    TEST_CLASS(WispNoiseTest)
    {
    public:
        TEST_METHOD(staysWithinItsRangeAroundZero)
        {
            for (const auto seed : {0u, 1u, 77u})
            {
                const WispNoise noise(seed);
                auto sum = 0.0;
                auto squares = 0.0;
                auto count = 0;
                for (const auto& ray : someRays(4000, 40))
                {
                    const auto value =
                        static_cast<double>(x1(noise.at(Float3x8(convert<Float3>(ray.origin)))));
                    Assert::IsTrue(std::abs(value) <= 1.0, L"within -1 and 1", LINE_INFO());
                    sum += value;
                    squares += value * value;
                    ++count;
                }
                Assert::AreEqual(0.0, sum / count, 0.03, L"the mean", LINE_INFO());
                const auto deviation = std::sqrt(squares / count);
                Assert::IsTrue(deviation > 0.35 && deviation < 0.55, std::to_wstring(deviation).c_str(), LINE_INFO());
            }
        }

        TEST_METHOD(isContinuousAlsoAcrossItsPeriod)
        {
            // steps of a hundredth of a wisp along lines through several periods, negative coordinates too: no jumps
            const WispNoise noise(3);
            const auto step = static_cast<Float>(0.01);
            for (const auto& ray : someRays(8, 10))
            {
                const auto origin = Float3x8(convert<Float3>(ray.origin));
                const auto direction = Float3x8(convert<Float3>(ray.direction));
                auto before = noise.at(multiplyAdd(direction, Float8(static_cast<Float>(-20)), origin));
                auto largest = Zero<Float>();
                // a NaN never raises the maximum
                auto allNumbers = allTrue(before == before);
                for (auto index = 1; index <= 4000; ++index)
                {
                    const auto distance = static_cast<Float>(-20) + static_cast<Float>(index) * step;
                    const auto value = noise.at(multiplyAdd(direction, Float8(distance), origin));
                    allNumbers = allNumbers && allTrue(value == value);
                    largest = std::max(largest, max(abs(value - before)));
                    before = value;
                }
                Assert::IsTrue(allNumbers, L"a value that is no number", LINE_INFO());
                Assert::IsTrue(largest < static_cast<Float>(0.08), std::to_wstring(largest).c_str(), LINE_INFO());
                Assert::IsTrue(largest > static_cast<Float>(0.005), L"it varies", LINE_INFO());
            }
        }

        TEST_METHOD(lanesAreIndependentAndSeedsDiffer)
        {
            const WispNoise noise(5);
            const WispNoise other(6);
            const auto rays = someRays(8, 6);
            Float3x8 points;
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                points.soaX[lane] = x(rays[lane].origin);
                points.soaY[lane] = y(rays[lane].origin);
                points.soaZ[lane] = z(rays[lane].origin);
            }
            const auto values = noise.at(points);
            auto same = 0;
            const auto others = other.at(points);
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                Assert::AreEqual(
                    x1(noise.at(Float3x8(convert<Float3>(rays[lane].origin)))), values[lane], static_cast<Float>(1e-6),
                    L"the point's own", LINE_INFO()
                );
                same += std::abs(values[lane] - others[lane]) < static_cast<Float>(1e-3) ? 1 : 0;
            }
            Assert::IsTrue(same < 2, L"another pattern", LINE_INFO());
        }
    };
}
