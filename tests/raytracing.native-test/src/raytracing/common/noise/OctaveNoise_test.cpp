#include "raytracing_tests.h"

#include <raytracing/common/noise/OctaveNoise.h>
#include <shading/sampling.h>

#include <cmath>
#include <format>

namespace raytracer::test
{
    TEST_CLASS(OctaveNoiseTest)
    {
        static constexpr auto Gain = static_cast<Float>(0.5);

        [[nodiscard]] static Float4 randomPoint(const UInt_32 index, const Float reach)
        {
            const auto hashes = shading::deriveSeeds(41u, index * 8u);
            const auto numbers = convert<Float8>(hashes >> 8u) * Float8(static_cast<Float>(2.0 / 16777216.0));
            return zeroW(lowerHalf(numbers) - One<Float4>()) * Float4(reach);
        }

    public:
        TEST_METHOD(gradientIsTheValuesOwn)
        {
            constexpr auto Step = static_cast<Float>(1.0 / 512.0);
            for (const auto shape : {NoiseShape::Smooth, NoiseShape::Ridged})
            {
                const auto noise = OctaveNoise(17u, 3, Gain, shape);
                auto errors = 0.0;
                auto slopes = 0.0;
                for (auto index = Zero<UInt_32>(); index < 500u; ++index)
                {
                    const auto point = randomPoint(index, static_cast<Float>(3));
                    const auto along = [&](const Float4& axis)
                    {
                        const auto step = axis * Float4(Step);
                        return (w(noise.at(point + step)) - w(noise.at(point - step))) / (Step + Step);
                    };
                    const auto differences =
                        Float4(along(OneX<Float4>()), along(OneY<Float4>()), along(OneZ<Float4>()), Zero<Float>());
                    const auto gradient = zeroW(noise.at(point));
                    errors += static_cast<double>(length3(gradient - differences));
                    slopes += static_cast<double>(length3(gradient));
                }
                // (a ridge between the two points of a difference counts there, few have one)
                Assert::IsTrue(slopes > 100.0, L"there are slopes", LINE_INFO());
                Assert::IsTrue(errors < 0.02 * slopes, std::format(L"{} of {}", errors, slopes).c_str(), LINE_INFO());
            }
        }

        TEST_METHOD(valuesReachTheSameRange)
        {
            for (const auto shape : {NoiseShape::Smooth, NoiseShape::Ridged})
            {
                for (const auto octaves : {ASizeT{1}, ASizeT{4}, OctaveNoise::MaxOctaves})
                {
                    const auto noise = OctaveNoise(3u, octaves, Gain, shape);
                    auto sum = 0.0;
                    auto squares = 0.0;
                    constexpr auto Count = 100000u;
                    for (auto index = Zero<UInt_32>(); index < Count; ++index)
                    {
                        const auto value =
                            static_cast<double>(w(noise.at(randomPoint(index, static_cast<Float>(100)))));
                        sum += value;
                        squares += value * value;
                    }
                    const auto mean = sum / Count;
                    Assert::AreEqual(0.0, mean, 0.01, L"the mean", LINE_INFO());
                    Assert::AreEqual(0.25, std::sqrt(squares / Count), 0.01, L"the deviation", LINE_INFO());
                }
            }
        }

        TEST_METHOD(whatIsAsSmallAsTheWidthFades)
        {
            const auto one = OctaveNoise(8u, 1, Gain, NoiseShape::Smooth);
            const auto point = randomPoint(3u, static_cast<Float>(3));
            const auto sharp = one.at(point);
            const auto blurred = one.at(point, One<Float>());
            Assert::IsTrue(length3(blurred) < length3(sharp), L"a width dims it", LINE_INFO());
            Assert::IsTrue(length3(blurred) > Zero<Float>(), L"not all of it", LINE_INFO());
            Assert::IsTrue(allTrue(one.at(point, OctaveNoise::VanishingWidth) == Zero<Float4>()), L"gone", LINE_INFO());
            Assert::IsTrue(
                allTrue(one.at(point, std::numeric_limits<Float>::infinity()) == Zero<Float4>()), L"infinite",
                LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(one.at(point, std::numeric_limits<Float>::quiet_NaN()) == Zero<Float4>()), L"no number",
                LINE_INFO()
            );
        }

        TEST_METHOD(aWidthTakesAboutTheMeanOverIt)
        {
            // against the mean of the noise over discs in the plane z = const
            for (const auto width : {static_cast<Float>(0.25), Half<Float>(), One<Float>()})
            {
                const auto noise = OctaveNoise(23u, 4, Gain, NoiseShape::Smooth);
                auto unfiltered = 0.0;
                auto filtered = 0.0;
                for (auto index = Zero<UInt_32>(); index < 300u; ++index)
                {
                    const auto point = randomPoint(index, static_cast<Float>(20));
                    auto mean = Zero<Float4>();
                    constexpr auto Samples = 256;
                    for (auto sample = 0; sample < Samples; ++sample)
                    {
                        const auto radius = Half<Float>() * width
                            * vectorization::sqrt((static_cast<Float>(sample) + Half<Float>()) / Samples);
                        const auto angle = static_cast<Float>(sample) * static_cast<Float>(2.399963);
                        const auto offset = Float4(std::cos(angle), std::sin(angle), Zero<Float>(), Zero<Float>());
                        mean += noise.at(point + offset * Float4(radius));
                    }
                    mean /= Float4(static_cast<Float>(Samples));
                    const auto pointError = zeroW(noise.at(point) - mean);
                    const auto widthError = zeroW(noise.at(point, width) - mean);
                    unfiltered += static_cast<double>(dot3(pointError, pointError));
                    filtered += static_cast<double>(dot3(widthError, widthError));
                }
                Logger::WriteMessage(std::format("width {}: {} of {}", width, filtered, unfiltered).c_str());
                Assert::IsTrue(filtered < 0.35 * unfiltered, std::format(L"{}", width).c_str(), LINE_INFO());
            }
        }

        TEST_METHOD(seedsGiveOtherNoise)
        {
            const auto point = randomPoint(1u, static_cast<Float>(5));
            const auto valueOf = [&](const unsigned seed)
            {
                return w(OctaveNoise(seed, 4, Gain, NoiseShape::Smooth).at(point));
            };
            Assert::AreEqual(valueOf(1u), valueOf(1u), L"the same", LINE_INFO());
            Assert::AreNotEqual(valueOf(1u), valueOf(2u), L"other", LINE_INFO());
        }
    };
}
