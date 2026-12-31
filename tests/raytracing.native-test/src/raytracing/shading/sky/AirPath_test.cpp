#include "raytracing_tests.h"

#include <raytracing/shading/sky/AirPath.h>
#include <raytracing/shading/sky/air_depth.h>

#include <array>
#include <cmath>

namespace raytracer::test
{
    using sky::AirPath;

    namespace
    {
        // A unit direction of that sine above the level
        [[nodiscard]] Float4 risingBy(const double sine)
        {
            return Float4(
                static_cast<Float>(std::sqrt(1.0 - sine * sine)), static_cast<Float>(sine), Zero<Float>(), Zero<Float>()
            );
        }

        [[nodiscard]] Float4 up(const double height)
        {
            return OneY<Float4>() * Float4(static_cast<Float>(height));
        }
    }

    TEST_CLASS(AirPathTest)
    {
    public:
        // Where it says that it reaches a height it has that height, and not before
        TEST_METHOD(reachesHeightsWhereItSays)
        {
            constexpr std::array Sines{-1.0, -0.4, -0.05, -0.03, -0.01, 0.0, 0.02, 0.5, 1.0};
            constexpr std::array Heights{0.0, 800.0, 2000.0, 3500.0, 9000.0};
            for (const auto sine : Sines)
            {
                for (const auto from : Heights)
                {
                    const auto path = AirPath(risingBy(sine), up(from));
                    for (const auto to : Heights)
                    {
                        const auto height = static_cast<Float>(to);
                        const auto tolerance = static_cast<Float>(3);
                        if (const auto falls = path.fallsTo(height); falls < AirPath::Never)
                        {
                            Assert::IsTrue(sine < 0.0 && to < from, L"falls", LINE_INFO());
                            Assert::AreEqual(height, path.heightAt(falls), tolerance, L"down there", LINE_INFO());
                            Assert::IsTrue(
                                path.sineAt(falls) <= static_cast<Float>(1e-3), L"still falling", LINE_INFO()
                            );
                        }
                        // (what falls to the ground goes on through the planet)
                        if (const auto rises = path.risesTo(height); rises < path.length())
                        {
                            Assert::AreEqual(height, path.heightAt(rises), tolerance, L"up there", LINE_INFO());
                            Assert::IsTrue(
                                path.sineAt(rises) >= static_cast<Float>(-1e-3), L"rising", LINE_INFO()
                            );
                        }
                        else
                        {
                            Assert::IsTrue(sine < 0.0 || to < from, L"never", LINE_INFO());
                        }
                    }
                }
            }
        }

        // It ends at the ground, at a surface before that, or not at all where it misses the ground
        TEST_METHOD(endsAtTheGroundOrASurface)
        {
            const auto down = AirPath(-OneY<Float4>(), up(2000.0));
            Assert::AreEqual(static_cast<Float>(2000), down.length(), static_cast<Float>(0.5), L"down", LINE_INFO());

            const auto onto = AirPath(-OneY<Float4>(), up(2000.0), static_cast<Float>(500));
            Assert::AreEqual(static_cast<Float>(500), onto.length(), L"to a roof", LINE_INFO());
            const auto beyond = AirPath(-OneY<Float4>(), up(2000.0), static_cast<Float>(5000));
            Assert::AreEqual(static_cast<Float>(5000), beyond.length(), L"in a pit below it", LINE_INFO());

            // the horizon lies 1.4 degrees below the level at 2 km
            Assert::IsTrue(AirPath(risingBy(-0.024), up(2000.0)).length() == AirPath::Never, L"past it", LINE_INFO());
            Assert::IsTrue(AirPath(risingBy(-0.026), up(2000.0)).length() < AirPath::Never, L"onto it", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), AirPath(risingBy(-0.1)).length(), L"on the ground", LINE_INFO());
            Assert::IsTrue(AirPath(risingBy(0.0)).length() == AirPath::Never, L"level", LINE_INFO());
        }

        // The air along it is as deep as its density summed up along it
        TEST_METHOD(theAirAlongItIsItsDensitySummedUp)
        {
            const auto air = sky::AirDepth{One<Float8>(), Zero<Float8>()};
            const auto haze = sky::AirDepth{Zero<Float8>(), One<Float8>()};
            for (const auto sine : {-1.0, -0.3, -0.06, -0.02, 0.0, 0.03, 0.4})
            {
                for (const auto from : {0.0, 1500.0, 6000.0})
                {
                    for (const auto length : {1500.0, 40000.0, 150000.0})
                    {
                        const auto path = AirPath(risingBy(sine), up(from), static_cast<Float>(length));
                        const auto distance = path.length();
                        constexpr auto Steps = 4000;
                        auto molecules = 0.0;
                        auto dust = 0.0;
                        const auto step = static_cast<double>(distance) / Steps;
                        for (auto index = 0; index < Steps; ++index)
                        {
                            // (below the ground as on it)
                            const auto height = std::max(
                                static_cast<double>(path.heightAt(static_cast<Float>((index + 0.5) * step))), 0.0
                            );
                            molecules += std::exp(-height / static_cast<double>(sky::AirDepth::MoleculesHeight));
                            dust += std::exp(-height / static_cast<double>(sky::AirDepth::HazeHeight));
                        }
                        // (Chapman's function by its bound: up to a tenth along the level, where next to no light
                        // passes)
                        const auto expected = static_cast<Float>(
                            molecules * step / static_cast<double>(sky::AirDepth::MoleculesHeight)
                        );
                        const auto ofHaze = static_cast<Float>(
                            dust * step / static_cast<double>(sky::AirDepth::HazeHeight)
                        );
                        const auto within = [](const Float value)
                        {
                            return static_cast<Float>(0.1) * value + static_cast<Float>(0.02);
                        };
                        Assert::AreEqual(
                            expected, x1(air.along(path, distance)), within(expected), L"molecules", LINE_INFO()
                        );
                        Assert::AreEqual(
                            ofHaze, x1(haze.along(path, distance)), within(ofHaze), L"haze", LINE_INFO()
                        );
                    }
                }
            }
        }
    };
}
