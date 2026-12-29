#include "raytracing_tests.h"

#include <raytracing/shading/device/device_noise.h>

#include <vectorization.h>

#include <cmath>
#include <utility>

namespace raytracer::test
{
    namespace
    {
        constexpr UInt_32 Numbers = 65536;
        constexpr UInt_32 Lanes = 8;
        constexpr UInt_32 Seed = 7;

        // The mean of numbers and their variance
        [[nodiscard]] std::pair<double, double> meanAndVariance(const auto& numbersFrom)
        {
            auto sum = 0.0;
            auto squares = 0.0;
            for (auto index = Zero<UInt_32>(); index < Numbers; index += Lanes)
            {
                const auto numbers = numbersFrom(index);
                sum += static_cast<double>(horizontalSum(numbers));
                squares += static_cast<double>(horizontalSum(numbers * numbers));
            }
            const auto mean = sum / Numbers;
            return {mean, squares / Numbers - mean * mean};
        }
    }

    TEST_CLASS(DeviceNoiseTest)
    {
    public:
        TEST_METHOD(normalNumbersHaveTheMean0AndTheVariance1)
        {
            const auto [mean, variance] =
                meanAndVariance([](const UInt_32 index) { return normalNumbers(Seed, index); });
            Assert::AreEqual(0.0, mean, 0.015, L"mean", LINE_INFO());
            Assert::AreEqual(1.0, variance, 0.03, L"variance", LINE_INFO());
        }

        // Poisson's variance is its mean
        TEST_METHOD(asManyPhotonsComeAsAreExpectedAndTheyVaryByTheRoot)
        {
            for (const auto expected : {0.05, 0.7, 5.0, 11.9, 12.1, 300.0})
            {
                const auto [mean, variance] = meanAndVariance([&](const UInt_32 index)
                {
                    return photonCounts(Float8(static_cast<Float>(expected)), Seed, index);
                });
                Assert::AreEqual(expected, mean, 0.02 * std::sqrt(expected), L"mean", LINE_INFO());
                Assert::AreEqual(expected, variance, 0.04 * expected, L"variance", LINE_INFO());
            }
        }

        TEST_METHOD(fewPhotonsAreWholeOnes)
        {
            for (auto index = Zero<UInt_32>(); index < Numbers; index += Lanes)
            {
                const auto expected = Float8(Float4(0, 1, 2, 4) / Float4(static_cast<Float>(8)), Float4(1, 3, 7, 11));
                const auto counts = photonCounts(expected, Seed, index);
                Assert::IsTrue(allTrue(counts == floor(counts)), L"whole", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), x1(counts), L"none without light", LINE_INFO());
            }
        }

        // The lanes that expect many don't change what the others get
        TEST_METHOD(eachLaneCountsByItself)
        {
            const auto few = photonCounts(Float8(static_cast<Float>(3)), Seed, Zero<UInt_32>());
            const auto many = photonCounts(Float8(static_cast<Float>(50)), Seed, Zero<UInt_32>());
            const auto mixed = photonCounts(Float8(3, 50, 3, 50, 3, 50, 3, 50), Seed, Zero<UInt_32>());
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                Assert::AreEqual(lane % 2 == 0 ? few[lane] : many[lane], mixed[lane], L"lane", LINE_INFO());
            }
        }
    };
}
