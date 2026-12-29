#include "raytracing_tests.h"

#include <raytracing/shading/color/rgb_luminance.h>
#include <raytracing/shading/sky/StarField.h>
#include <raytracing/shading/spectral/cmf.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string>

namespace raytracer::test
{
    using sky::StarField;

    namespace
    {
        [[nodiscard]] Float8 testWavelengths()
        {
            return spectral::wavelengthsAt(spectral::LAMBDA_MIN + Half<Float>() * spectral::DELTA_LAMBDA);
        }

        // The luminance of a spectrum at the test's wavelengths, 50 nm apart
        [[nodiscard]] double luminance(const Float8& light)
        {
            const auto yBar = spectral::cmfAt(testWavelengths()).yBar;
            return static_cast<double>(horizontalSum(light * yBar) / horizontalSum(yBar));
        }

        [[nodiscard]] double shown(const StarField& field, const Float4& direction, const double spread)
        {
            return luminance(field.radiance(direction, static_cast<Float>(spread), testWavelengths()));
        }

        // The index-th of count directions spread evenly over the sphere (Fibonacci's spiral)
        [[nodiscard]] Float4 evenDirection(const int index, const int count)
        {
            const auto height = 1.0 - (2.0 * index + 1.0) / count;
            const auto level = std::sqrt(1.0 - height * height);
            const auto turn = std::fmod(index * std::numbers::phi, 1.0) * 2.0 * std::numbers::pi;
            return Float4(
                static_cast<Float>(level * std::cos(turn)), static_cast<Float>(height),
                static_cast<Float>(level * std::sin(turn)), Zero<Float>()
            );
        }

        // The mean over the directions whose height lies within the bounds
        [[nodiscard]] double
        meanShown(const StarField& field, const double spread, const int count, const double least, const double most)
        {
            auto sum = 0.0;
            auto directions = 0;
            for (auto index = 0; index < count; ++index)
            {
                const auto direction = evenDirection(index, count);
                const auto height = std::abs(static_cast<double>(y(direction)));
                if (height >= least && height <= most)
                {
                    sum += shown(field, direction, spread);
                    ++directions;
                }
            }
            return sum / directions;
        }

        // The direction, of 40000, where the most light comes from
        [[nodiscard]] Float4 brightestDirection(const StarField& field, const double spread)
        {
            auto brightest = OneY<Float4>();
            auto most = 0.0;
            for (auto index = 0; index < 40000; ++index)
            {
                const auto direction = evenDirection(index, 40000);
                if (const auto light = shown(field, direction, spread); light > most)
                {
                    most = light;
                    brightest = direction;
                }
            }
            return brightest;
        }
    }

    TEST_CLASS(StarFieldTest)
    {
    public:
        // A seed's stars are the same with every compiler and in both precisions: their places, their light and their
        // colours (the values of the MSVC build, by the direction's index as the weight)
        TEST_METHOD(aSeedGivesItsStars)
        {
            const auto fingerprint = [](const StarField& field)
            {
                auto sum = 0.0;
                auto colors = 0.0;
                for (auto index = 0; index < 4096; ++index)
                {
                    const auto light = field.radiance(
                        evenDirection(index, 4096), static_cast<Float>(0.02), testWavelengths()
                    );
                    sum += luminance(light) * (index % 64 + 1);
                    colors += static_cast<double>(light[1] - light[6]) * (index % 64 + 1);
                }
                return std::array{sum * 1e9, colors * 1e9};
            };
            const auto six = fingerprint(StarField(6, One<Float>()));
            Assert::AreEqual(468641.0, six[0], 50.0, L"the light", LINE_INFO());
            Assert::AreEqual(126006.0, six[1], 20.0, L"the colours", LINE_INFO());
            const auto seven = fingerprint(StarField(7, One<Float>()));
            Assert::IsTrue(std::abs(seven[0] / six[0] - 1.0) > 1e-3, L"another seed's", LINE_INFO());
        }

        // The stars and their glow add up to the light of the real sky at every resolution
        TEST_METHOD(theLightIsTheSameAtEveryResolution)
        {
            const StarField field(3, One<Float>());
            // (the bright stars are few: a seed has more or less light than the mean)
            const auto fine = meanShown(field, 0.008, 400000, 0.0, 1.0);
            const auto mean = static_cast<double>(field.meanLuminance());
            Assert::AreEqual(1.0, fine / mean, 0.05, L"per the mean", LINE_INFO());
            for (const auto spread : {0.016, 0.03, 0.06})
            {
                const auto coarse = meanShown(field, spread, static_cast<int>(25.6 / (spread * spread)), 0.0, 1.0);
                Assert::AreEqual(1.0, coarse / fine, 0.03, std::to_wstring(spread).c_str(), LINE_INFO());
            }
            // all of the sky's stars: 134 stars of magnitude 10 per square degree, 0.35 mlx on a surface facing up
            Assert::AreEqual(3.5e-9, mean, 0.1e-9, L"the mean", LINE_INFO());
        }

        // A star's light doesn't depend on where it lies between the rays
        TEST_METHOD(aStarDoesNotFlicker)
        {
            const StarField field(11, One<Float>());
            constexpr auto Spread = 0.004;
            const auto star = brightestDirection(field, 0.02);
            // the brightest point around it, then the light of a grid of rays shifted by parts of their distance
            const auto across = normalize3(cross3(star, OneY<Float4>()));
            const auto along = cross3(across, star);
            const auto at = [&](const Float4& middle, const double u, const double v)
            {
                return normalize3(
                    middle + across * Float4(static_cast<Float>(u)) + along * Float4(static_cast<Float>(v))
                );
            };
            auto middle = star;
            auto most = 0.0;
            for (auto step = 0; step < 40 * 40; ++step)
            {
                const auto direction = at(star, (step % 40 - 20) * 0.001, (step / 40 - 20) * 0.001);
                if (const auto light = shown(field, direction, Spread); light > most)
                {
                    most = light;
                    middle = direction;
                }
            }
            auto least = 1.0;
            auto largest = 0.0;
            for (auto shift = 0; shift < 64; ++shift)
            {
                auto sum = 0.0;
                for (auto ray = 0; ray < 25; ++ray)
                {
                    sum += shown(
                        field,
                        at(middle, (ray % 5 - 2 + shift % 8 / 8.0) * Spread, (ray / 5 - 2 + shift / 8 / 8.0) * Spread),
                        Spread
                    );
                }
                least = std::min(least, sum);
                largest = std::max(largest, sum);
            }
            Assert::IsTrue(least > 0.88 * largest, std::to_wstring(least / largest).c_str(), LINE_INFO());
        }

        // The glow for rays that gather light: the same on average, more along the galaxy's plane, without stars
        TEST_METHOD(theGlowIsTheMeanLight)
        {
            const StarField field(5, One<Float>());
            constexpr auto Count = 20000;
            auto sum = 0.0;
            for (auto index = 0; index < Count; ++index)
            {
                sum += luminance(field.glow(evenDirection(index, Count), testWavelengths()));
            }
            const auto mean = static_cast<double>(field.meanLuminance());
            Assert::AreEqual(1.0, sum / Count / mean, 0.02, L"the mean", LINE_INFO());
            const auto plane = field.glowLuminance(OneX<Float4>());
            Assert::AreEqual(plane, field.glowLuminance(OneZ<Float4>()), Zero<Float>(), L"no clouds", LINE_INFO());
            // (Megill and Roach: from about 510 stars of magnitude 10 per square degree to 40)
            Assert::AreEqual(
                13.0, static_cast<double>(plane / field.glowLuminance(OneY<Float4>())), 2.0, L"the band", LINE_INFO()
            );
            Assert::AreEqual(
                mean, static_cast<double>(color::rgbLuminance(field.meanRGB())), 0.01 * mean, L"its RGB", LINE_INFO()
            );
        }

        // The band is the galaxy's: without one the stars are spread evenly, with as much light
        TEST_METHOD(theGalaxyGathersTheStars)
        {
            const StarField band(4, One<Float>());
            const StarField even(4, Zero<Float>());
            constexpr auto Rays = 60000;
            const auto ratio = [](const StarField& field)
            {
                return meanShown(field, 0.03, Rays, 0.0, 0.1) / meanShown(field, 0.03, Rays, 0.6, 1.0);
            };
            Assert::IsTrue(ratio(band) > 5.0, std::to_wstring(ratio(band)).c_str(), LINE_INFO());
            Assert::AreEqual(1.0, ratio(even), 0.15, L"even", LINE_INFO());
            Assert::AreEqual(
                band.meanLuminance(), even.meanLuminance(), static_cast<Float>(1e-4) * band.meanLuminance(),
                L"the same light", LINE_INFO()
            );
        }

        // Every direction has a light, at the poles and the edges of the cells too, and at any spread
        TEST_METHOD(everyDirectionHasItsLight)
        {
            const StarField field(9, One<Float>());
            for (const auto& direction :
                 {OneX<Float4>(), OneY<Float4>(), OneZ<Float4>(), -OneX<Float4>(), -OneY<Float4>(), -OneZ<Float4>()})
            {
                for (const auto spread : {0.0, 1e-5, 1e-3, 0.1, 3.0})
                {
                    const auto light = shown(field, direction, spread);
                    Assert::IsTrue(std::isfinite(light) && light > 0.0, std::to_wstring(spread).c_str(), LINE_INFO());
                }
            }
        }

        TEST_METHOD(showsComparesTheSeedAndTheGalaxy)
        {
            const StarField field(2, Half<Float>());
            Assert::IsTrue(field.shows(2, Half<Float>()), L"the same", LINE_INFO());
            Assert::IsFalse(field.shows(3, Half<Float>()), L"the seed", LINE_INFO());
            Assert::IsFalse(field.shows(2, One<Float>()), L"the galaxy", LINE_INFO());
        }
    };
}
