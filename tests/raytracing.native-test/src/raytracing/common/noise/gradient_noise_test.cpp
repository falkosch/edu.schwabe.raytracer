#include "raytracing_tests.h"

#include <raytracing/common/noise/gradient_noise.h>
#include <shading/sampling.h>

#include <cmath>
#include <format>

namespace raytracer::test
{
    TEST_CLASS(GradientNoiseTest)
    {
        // 8 random points within 1000 cells to each side of 0
        [[nodiscard]] static Float3x8 randomPoints(const UInt_32 block)
        {
            const auto numbers = [block](const UInt_32 axis)
            {
                const auto hashes = shading::deriveSeeds(axis + 77u, block * 8u);
                return convert<Float8>(hashes >> 8u) * Float8(static_cast<Float>(2000.0 / 16777216.0))
                    - Float8(static_cast<Float>(1000));
            };
            return Float3x8(numbers(0u), numbers(1u), numbers(2u));
        }

    public:
        TEST_METHOD(gradientsAreTheNoisesOwn)
        {
            constexpr auto Step = static_cast<Float>(1.0 / 128.0);
            const auto seeds = shading::deriveSeeds(5u, 0u);
            for (auto block = Zero<UInt_32>(); block < 64u; ++block)
            {
                // (near 0, where the steps have bits left)
                const auto points = randomPoints(block) * Float8(static_cast<Float>(0.01));
                const auto noise = gradientNoise(points, seeds);
                const auto along = [&](const Float3& axis)
                {
                    const auto step = Float3x8(axis * Float3(Step));
                    return (gradientNoise(points + step, seeds).values - gradientNoise(points - step, seeds).values)
                        / Float8(Step + Step);
                };
                const auto differences = Float3x8(along(OneX<Float3>()), along(OneY<Float3>()), along(OneZ<Float3>()));
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    constexpr auto Tolerance = static_cast<Float>(3e-3);
                    Assert::AreEqual(differences.soaX[lane], noise.gradients.soaX[lane], Tolerance, L"x", LINE_INFO());
                    Assert::AreEqual(differences.soaY[lane], noise.gradients.soaY[lane], Tolerance, L"y", LINE_INFO());
                    Assert::AreEqual(differences.soaZ[lane], noise.gradients.soaZ[lane], Tolerance, L"z", LINE_INFO());
                }
            }
        }

        TEST_METHOD(statisticsAreAsMeasured)
        {
            auto sum = 0.0;
            auto squares = 0.0;
            auto absolutes = 0.0;
            double slopes[3]{};
            auto most = 0.0;
            constexpr auto Blocks = 1u << 17u;
            for (auto block = Zero<UInt_32>(); block < Blocks; ++block)
            {
                const auto noise = gradientNoise(randomPoints(block), shading::deriveSeeds(3u, block % 7u));
                const auto& g = noise.gradients;
                sum += static_cast<double>(horizontalSum(noise.values));
                squares += static_cast<double>(horizontalSum(noise.values * noise.values));
                absolutes += static_cast<double>(horizontalSum(abs(noise.values)));
                slopes[0] += static_cast<double>(horizontalSum(g.soaX * g.soaX));
                slopes[1] += static_cast<double>(horizontalSum(g.soaY * g.soaY));
                slopes[2] += static_cast<double>(horizontalSum(g.soaZ * g.soaZ));
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    most = std::max(most, static_cast<double>(vectorization::abs(noise.values[lane])));
                }
            }
            constexpr auto Count = 8.0 * Blocks;
            const auto deviation = std::sqrt(squares / Count);
            const auto absolute = absolutes / Count;
            const auto absoluteDeviation = std::sqrt(squares / Count - absolute * absolute);
            const auto message = std::format(
                "mean {} deviation {} absolute {} its deviation {} most {} slopes {} {} {}", sum / Count, deviation,
                absolute, absoluteDeviation, most, std::sqrt(slopes[0] / Count), std::sqrt(slopes[1] / Count),
                std::sqrt(slopes[2] / Count)
            );
            Logger::WriteMessage(message.c_str());
            Assert::AreEqual(0.0, sum / Count, 1e-3, L"the mean", LINE_INFO());
            Assert::AreEqual(static_cast<double>(GradientNoiseDeviation), deviation, 1e-3, L"deviation", LINE_INFO());
            Assert::AreEqual(static_cast<double>(GradientNoiseMeanAbsolute), absolute, 1e-3, L"absolute", LINE_INFO());
            Assert::AreEqual(
                static_cast<double>(GradientNoiseAbsoluteDeviation), absoluteDeviation, 1e-3, L"absolute's",
                LINE_INFO()
            );
            Assert::IsTrue(most < 1.2, L"the largest", LINE_INFO());
            // no axis is steeper than another
            Assert::AreEqual(1.0, slopes[0] / slopes[1], 0.01, L"x to y", LINE_INFO());
            Assert::AreEqual(1.0, slopes[2] / slopes[1], 0.01, L"z to y", LINE_INFO());
        }

        TEST_METHOD(cornersAreZeroAndSeedsDiffer)
        {
            const auto corners = Float3x8(Float3(Two<Float>(), static_cast<Float>(-3), static_cast<Float>(5)));
            const auto seeds = shading::deriveSeeds(9u, 0u);
            const auto atCorners = gradientNoise(corners, seeds);
            const auto within = gradientNoise(corners + Float3x8(Half<Float3>()), seeds);
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                Assert::AreEqual(Zero<Float>(), atCorners.values[lane], Epsilon<Float>(), L"a corner", LINE_INFO());
                for (auto other = lane + One<ASizeT>(); other < Float8::SIZE; ++other)
                {
                    Assert::AreNotEqual(within.values[lane], within.values[other], L"two seeds", LINE_INFO());
                }
            }
        }

        TEST_METHOD(eachLaneIsItsPointsOwn)
        {
            const auto points = randomPoints(4u);
            const auto seeds = shading::deriveSeeds(1u, 0u);
            const auto together = gradientNoise(points, seeds);
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                const auto alone = gradientNoise(Float3x8(aos(points, lane)), UInt8_32(seeds[lane]));
                Assert::AreEqual(together.values[lane], alone.values[0], L"the value", LINE_INFO());
                Assert::AreEqual(together.gradients.soaY[lane], alone.gradients.soaY[7], L"the slope", LINE_INFO());
            }
        }
    };
}
