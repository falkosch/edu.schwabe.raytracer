#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/water/CausticNet.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <thread>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(CausticNetTest)
    {
        static constexpr auto Eta = static_cast<Float>(1 / 1.333);

        static std::shared_ptr<const WaterWaves> wavesUnder(const double wind, const double fetch)
        {
            WaveConditions conditions;
            conditions.wind = static_cast<Float>(wind);
            conditions.fetch = static_cast<Float>(fetch);
            return std::make_shared<const WaterWaves>(conditions);
        }

        static LightInfo sunFrom(const Float4& direction, const double angularRadius = 0.00465)
        {
            LightInfo light;
            light.direction = normalize3(direction);
            light.setAngularRadius(static_cast<Float>(angularRadius));
            return light;
        }

        static LightInfo lampAt(const Float4& position, const double radius = 0)
        {
            LightInfo light;
            light.position = position;
            light.radius = static_cast<Float>(radius);
            return light;
        }

        struct Spread
        {
            Float mean;
            Float deviation;
        };

        static Spread spreadOf(CausticNet& net, const double depth, const double width, const double extent = 4)
        {
            constexpr auto Side = 160;
            auto sum = 0.0;
            auto squares = 0.0;
#pragma omp parallel for reduction(+ : sum, squares)
            for (auto index = 0; index < Side * Side; ++index)
            {
                const auto x = extent * ((index % Side + 0.5) / Side - 0.5);
                const auto z = extent * ((index / Side + 0.5) / Side - 0.5);
                const auto value = static_cast<double>(net.at(
                    Float4(static_cast<Float>(x), static_cast<Float>(-depth), static_cast<Float>(z), One<Float>()),
                    static_cast<Float>(width)
                ));
                sum += value;
                squares += value * value;
            }
            const auto count = static_cast<double>(Side * Side);
            const auto mean = sum / count;
            return {
                static_cast<Float>(mean), static_cast<Float>(std::sqrt(std::max(squares / count - mean * mean, 0.0)))
            };
        }

    public:
        // Where the light goes, counted: that of a fine grid of the waves around a point, each place of it bent by its
        // slope, as much as lands in a disc of the width per what still water sends there
        static double countedAt(
            const WaterWaves& waves, const LightInfo& light, const double pointX, const double pointZ,
            const double depth, const double width, const double around, const double step
        )
        {
            const auto eta = static_cast<double>(Eta);
            const auto lx = static_cast<double>(x(light.direction));
            const auto ly = static_cast<double>(y(light.direction));
            const auto lz = static_cast<double>(z(light.direction));
            const auto below = std::sqrt(1.0 - eta * eta * (1.0 - ly * ly));
            const auto entryX = pointX + depth * eta * lx / below;
            const auto entryZ = pointZ + depth * eta * lz / below;
            const auto count = static_cast<int>(around / step);
            auto sum = 0.0;
            for (auto row = -count; row <= count; ++row)
            {
                for (auto column = -count; column <= count; ++column)
                {
                    const auto placeX = entryX + column * step;
                    const auto placeZ = entryZ + row * step;
                    const auto wave = waves.at(
                        Float4(static_cast<Float>(placeX), Zero<Float>(), static_cast<Float>(placeZ), One<Float>()),
                        static_cast<Float>(step)
                    );
                    const auto sx = static_cast<double>(x(wave));
                    const auto sz = static_cast<double>(z(wave));
                    const auto perLength = 1.0 / std::sqrt(1.0 + sx * sx + sz * sz);
                    const auto cosine = (ly - sx * lx - sz * lz) * perLength;
                    const auto along =
                        (eta * cosine - std::sqrt(1.0 - eta * eta * (1.0 - cosine * cosine))) * perLength;
                    const auto run = (depth + static_cast<double>(w(wave))) / (eta * ly - along);
                    const auto offX = placeX + run * (-along * sx - eta * lx) - pointX;
                    const auto offZ = placeZ + run * (-along * sz - eta * lz) - pointZ;
                    if (offX * offX + offZ * offZ < 0.25 * width * width)
                    {
                        sum += 1.0 - (sx * lx + sz * lz) / ly;
                    }
                }
            }
            return sum * step * step / (0.25 * std::numbers::pi * width * width);
        }

        // How alike the net and the count are at places all over it: their correlation, and the deviation of each
        struct Likeness
        {
            Float correlation;
            Float counted;
            Float own;
        };

        static Likeness likenessTo(
            const std::shared_ptr<const WaterWaves>& waves, const LightInfo& light, const double depth,
            const double width, const double around, const double step
        )
        {
            CausticNet net(std::make_shared<WavePatches>(waves), Zero<Float>(), Eta, light);
            constexpr auto Points = 60;
            std::vector<double> counts(Points);
            std::vector<double> values(Points);
#pragma omp parallel for
            for (auto index = 0; index < Points; ++index)
            {
                const auto x = 0.171 * index;
                const auto z = 0.093 * (index * 7 % Points);
                counts[static_cast<ASizeT>(index)] = countedAt(*waves, light, x, z, depth, width, around, step);
                values[static_cast<ASizeT>(index)] = static_cast<double>(net.at(
                    Float4(static_cast<Float>(x), static_cast<Float>(-depth), static_cast<Float>(z), One<Float>()),
                    static_cast<Float>(width)
                ));
            }
            auto meanA = 0.0;
            auto meanB = 0.0;
            for (auto index = Zero<ASizeT>(); index < counts.size(); ++index)
            {
                meanA += counts[index] / Points;
                meanB += values[index] / Points;
            }
            auto together = 0.0;
            auto squaresA = 0.0;
            auto squaresB = 0.0;
            for (auto index = Zero<ASizeT>(); index < counts.size(); ++index)
            {
                together += (counts[index] - meanA) * (values[index] - meanB);
                squaresA += (counts[index] - meanA) * (counts[index] - meanA);
                squaresB += (values[index] - meanB) * (values[index] - meanB);
            }
            return {
                static_cast<Float>(together / std::sqrt(squaresA * squaresB)),
                static_cast<Float>(std::sqrt(squaresA / Points)), static_cast<Float>(std::sqrt(squaresB / Points))
            };
        }

        // The light lands where the count says: sharp in shallow water, by the larger waves deeper down, from a high
        // and from a low sun
        TEST_METHOD(itIsWhereTheLightGoes)
        {
            const auto high = sunFrom(
                Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.2), Zero<Float>()), 0
            );
            const auto low = sunFrom(
                Float4(static_cast<Float>(1.2), One<Float>(), static_cast<Float>(-0.4), Zero<Float>()), 0
            );
            struct Case
            {
                double fetch;
                LightInfo light;
                double depth;
                double width;
                double around;
                double step;
                const wchar_t* name;
            };
            for (const auto& [fetch, light, depth, width, around, step, name] : {
                     Case{8, high, 0.2, 0.02, 0.08, 0.002, L"shallow"}, Case{8, low, 0.2, 0.02, 0.16, 0.002, L"low"},
                     Case{8, high, 1.3, 0.02, 0.2, 0.002, L"a pool"},
                     Case{1000, high, 1.3, 0.04, 0.35, 0.003, L"a lake"}
                 })
            {
                const auto [likeness, counted, own] =
                    likenessTo(wavesUnder(3, fetch), light, depth, width, around, step);
                Assert::IsTrue(likeness > static_cast<Float>(0.93), name, LINE_INFO());
                Assert::AreEqual(One<Float>(), own / counted, static_cast<Float>(0.25), name, LINE_INFO());
            }
        }

        // The waves share the light out, they don't make any: from the sun and from lamps, at every depth and width
        TEST_METHOD(theyShareTheLightOut)
        {
            const auto sun = sunFrom(
                Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.2), Zero<Float>())
            );
            const auto lamp = lampAt(Float4(One<Float>(), static_cast<Float>(3), Half<Float>(), One<Float>()), 0.02);
            for (const auto& light : {sun, lamp})
            {
                for (const auto fetch : {8.0, 1000.0})
                {
                    CausticNet net(
                        std::make_shared<WavePatches>(wavesUnder(3, fetch)), Zero<Float>(), Eta, light
                    );
                    for (const auto depth : {0.1, 0.4, 1.3, 4.0})
                    {
                        for (const auto width : {0.02, 0.3})
                        {
                            const auto spread = spreadOf(net, depth, width, 1.5 + 1.5 * depth);
                            Assert::AreEqual(
                                One<Float>(), spread.mean, static_cast<Float>(0.05),
                                (std::to_wstring(depth) + L" deep, " + std::to_wstring(width) + L" wide").c_str(),
                                LINE_INFO()
                            );
                        }
                    }
                }
            }
        }

        // A net shows in shallow water, less of it to a wide ray and none from a large lamp, over the water and in
        // still water
        TEST_METHOD(whatBlursItTakesItAway)
        {
            const auto above = Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.2), Zero<Float>());
            const auto patches = std::make_shared<WavePatches>(wavesUnder(3, 8));
            CausticNet sharp(patches, Zero<Float>(), Eta, sunFrom(above));
            const auto contrast = spreadOf(sharp, 0.3, 0.01).deviation;
            Assert::IsTrue(contrast > static_cast<Float>(0.4), L"a net", LINE_INFO());
            Assert::IsTrue(spreadOf(sharp, 0.3, 0.1).deviation < Half<Float>() * contrast, L"wide", LINE_INFO());
            CausticNet large(patches, Zero<Float>(), Eta, sunFrom(above, 0.3));
            Assert::IsTrue(spreadOf(large, 0.3, 0.01).deviation < static_cast<Float>(0.1), L"large", LINE_INFO());
            Assert::AreEqual(
                One<Float>(), sharp.at(Float4(One<Float>(), static_cast<Float>(0.01), One<Float>(), One<Float>()),
                                       Zero<Float>()), L"over the water", LINE_INFO()
            );
            CausticNet still(
                std::make_shared<WavePatches>(wavesUnder(0, 8)), Zero<Float>(), Eta, sunFrom(above)
            );
            Assert::AreEqual(Zero<Float>(), spreadOf(still, 1, 0.01).deviation, L"still", LINE_INFO());
        }

        // Whichever thread asks first
        TEST_METHOD(allThreadsSeeTheSame)
        {
            const auto sun = sunFrom(
                Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.2), Zero<Float>())
            );
            constexpr auto Points = 2048;
            const auto pointOf = [](const int index)
            {
                return Float4(
                    static_cast<Float>(0.001 * (index * 37 % Points)), static_cast<Float>(-0.2 - 0.0001 * index),
                    static_cast<Float>(0.001 * (index * 101 % Points)), One<Float>()
                );
            };
            CausticNet alone(std::make_shared<WavePatches>(wavesUnder(3, 8)), Zero<Float>(), Eta, sun);
            CausticNet shared(std::make_shared<WavePatches>(wavesUnder(3, 8)), Zero<Float>(), Eta, sun);
            std::vector<Float> values(Points);
            std::vector<std::thread> threads;
            constexpr auto Threads = 8;
            for (auto thread = 0; thread < Threads; ++thread)
            {
                threads.emplace_back([&, thread]
                {
                    // (all ask for all, each from another place on; one of them writes)
                    for (auto step = 0; step < Points; ++step)
                    {
                        const auto index = (step + thread * Points / Threads) % Points;
                        const auto value = shared.at(pointOf(index), static_cast<Float>(0.05));
                        if (index % Threads == thread)
                        {
                            values[static_cast<ASizeT>(index)] = value;
                        }
                    }
                });
            }
            for (auto& thread : threads)
            {
                thread.join();
            }
            for (auto index = 0; index < Points; ++index)
            {
                Assert::AreEqual(
                    alone.at(pointOf(index), static_cast<Float>(0.05)), values[static_cast<ASizeT>(index)],
                    L"the same", LINE_INFO()
                );
            }
            Assert::AreEqual(alone.size(), shared.size(), L"as many tiles", LINE_INFO());
        }
    };
}
