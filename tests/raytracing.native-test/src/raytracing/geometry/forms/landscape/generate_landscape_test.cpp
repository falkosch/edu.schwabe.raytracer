#include "raytracing_tests.h"

#include "raytracing/geometry/forms/landscape/generate_landscape.h"
#include "raytracing/geometry/forms/landscape/raise_relief.h"

#include <omp.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] LandscapeParameters smallLandscape()
        {
            LandscapeParameters parameters;
            parameters.resolution = 96;
            return parameters;
        }

        template <typename Visitor>
        void forEachPoint(const HeightGrid& grid, const Visitor& visit)
        {
            for (auto j = Zero<ASizeT>(); j < grid.getRows(); ++j)
            {
                for (auto i = Zero<ASizeT>(); i < grid.getColumns(); ++i)
                {
                    visit(i, j, j * grid.getStride() + i);
                }
            }
        }

        // FNV-1a over the heights' bits
        [[nodiscard]] std::uint64_t checksum(const HeightGrid& grid)
        {
            auto sum = std::uint64_t{14695981039346656037u};
            forEachPoint(grid, [&](ASizeT, ASizeT, const ASizeT at)
            {
                sum = (sum ^ std::bit_cast<std::uint32_t>(static_cast<float>(grid.getHeights()[at])))
                    * std::uint64_t{1099511628211u};
            });
            return sum;
        }

        [[nodiscard]] Float mean(const HeightGrid& grid)
        {
            auto sum = 0.0;
            forEachPoint(grid, [&](ASizeT, ASizeT, const ASizeT at) { sum += grid.getHeights()[at]; });
            return static_cast<Float>(sum / static_cast<double>(grid.getColumns() * grid.getRows()));
        }
    }

    TEST_CLASS(GenerateLandscapeTest)
    {
        // Every third point of the ground, and its edges
        TEST_METHOD(aCoarserGridHasPointsOfTheGround)
        {
            auto parameters = smallLandscape();
            parameters.size = Float2(static_cast<Float>(10), static_cast<Float>(6.1));
            const auto fine = generateLandscape(parameters);
            const auto coarse = fine.coarser(ASizeT{5});
            Assert::AreEqual(ASizeT{97}, fine.getColumns(), L"columns", LINE_INFO());
            Assert::AreEqual(ASizeT{21}, coarse.getColumns(), L"96 cells by 5", LINE_INFO());
            Assert::AreEqual(ASizeT{13}, coarse.getRows(), L"59 cells by 5", LINE_INFO());
            forEachPoint(coarse, [&](const ASizeT i, const ASizeT j, const ASizeT at)
            {
                const auto from = min(j * 5, fine.getRows() - 1) * fine.getStride() + min(i * 5, fine.getColumns() - 1);
                Assert::AreEqual(fine.getHeights()[from], coarse.getHeights()[at], L"height", LINE_INFO());
                Assert::AreEqual(fine.getXs()[from], coarse.getXs()[at], L"x", LINE_INFO());
                Assert::AreEqual(fine.getZs()[from], coarse.getZs()[at], L"z", LINE_INFO());
            });
            const auto sides = coarse.getSpacing() * Float2(static_cast<Float>(20), static_cast<Float>(12));
            Assert::AreEqual(x(parameters.size), x(sides), static_cast<Float>(1e-4), L"as wide", LINE_INFO());
            Assert::AreEqual(y(parameters.size), y(sides), static_cast<Float>(1e-4), L"as long", LINE_INFO());
            Assert::IsTrue(checksum(fine.coarser(One<ASizeT>())) == checksum(fine), L"the same by ones", LINE_INFO());
        }

        TEST_METHOD(aSeedGivesTheSameGroundWithAnyNumberOfThreads)
        {
            auto parameters = smallLandscape();
            const auto sum = checksum(generateLandscape(parameters));
            const auto threads = omp_get_max_threads();
            omp_set_num_threads(1);
            const auto alone = checksum(generateLandscape(parameters));
            omp_set_num_threads(threads);
            Assert::IsTrue(sum == alone, L"one thread", LINE_INFO());

            for (auto seed = 2u; seed < 12u; ++seed)
            {
                parameters.seed = seed;
                Assert::IsFalse(sum == checksum(generateLandscape(parameters)), L"another seed", LINE_INFO());
            }
        }

        // The same bits with MSVC and clang-cl: a scene looks alike whichever built the app. (Another one is no error
        // by itself, but every scene's ground changes with it: look at them.)
        TEST_METHOD(aSeedGivesTheSameGroundWithEachCompiler)
        {
            auto parameters = smallLandscape();
            parameters.warp = Half<Float>();
            parameters.edge = One<Float>();
            parameters.clearings = {{.outline = {Float2(One<Float>()), Float2(static_cast<Float>(3), One<Float>()),
                                                 Float2(static_cast<Float>(2), static_cast<Float>(3))},
                                     .blend = One<Float>()}};
            if constexpr (sizeof(Float) == sizeof(float))
            {
                const auto sum = checksum(generateLandscape(parameters));
                Assert::AreEqual(std::uint64_t{3695160786353321241u}, sum, L"the ground's bits", LINE_INFO());
            }
        }

        TEST_METHOD(withoutErosionTheGroundIsTheRelief)
        {
            auto parameters = smallLandscape();
            parameters.erosion = Zero<Float>();
            parameters.steepest = static_cast<Float>(90);
            const auto relief = raiseRelief(parameters, parameters.resolution);
            Assert::IsTrue(checksum(relief) == checksum(generateGround(parameters)), L"the relief", LINE_INFO());

            // a trace of it changes a trace: no step at 0
            parameters.erosion = static_cast<Float>(1e-4);
            const auto touched = generateGround(parameters);
            auto most = Zero<Float>();
            auto allNumbers = true;
            forEachPoint(relief, [&](ASizeT, ASizeT, const ASizeT at)
            {
                // a NaN never raises the maximum
                const auto change = std::abs(relief.getHeights()[at] - touched.getHeights()[at]);
                allNumbers = allNumbers && change == change;
                most = max(most, change);
            });
            Assert::IsTrue(allNumbers, L"a height that is no number", LINE_INFO());
            Assert::IsTrue(most < static_cast<Float>(0.02) * parameters.height, L"hardly any", LINE_INFO());
        }

        TEST_METHOD(theHeightIsWhatTheReliefReaches)
        {
            for (auto seed = 1u; seed < 20u; ++seed)
            {
                auto parameters = smallLandscape();
                parameters.seed = seed;
                parameters.featureSize = One<Float>();
                parameters.ridges = Zero<Float>();
                const auto relief = raiseRelief(parameters, parameters.resolution);
                Assert::IsTrue(relief.lowest() >= Zero<Float>(), L"none below the sea", LINE_INFO());
                Assert::AreEqual(
                    Half<Float>() * parameters.height, mean(relief), static_cast<Float>(0.12) * parameters.height,
                    L"half of it on average", LINE_INFO()
                );
                Assert::IsTrue(
                    relief.highest() > static_cast<Float>(0.8) * parameters.height
                    && relief.highest() < static_cast<Float>(2) * parameters.height, L"about its height", LINE_INFO()
                );
            }
        }

        TEST_METHOD(riversWearTheGroundDown)
        {
            auto parameters = smallLandscape();
            parameters.steepest = static_cast<Float>(90);
            auto before = std::numeric_limits<Float>::max();
            for (const auto erosion : {0.0, 0.3, 1.0, 3.0, 10.0, 100.0})
            {
                parameters.erosion = static_cast<Float>(erosion);
                const auto ground = generateGround(parameters);
                Assert::IsTrue(ground.lowest() >= Zero<Float>(), L"not below the sea", LINE_INFO());
                Assert::IsTrue(mean(ground) < before, L"lower", LINE_INFO());
                before = mean(ground);
            }
            Assert::IsTrue(before < static_cast<Float>(0.1) * parameters.height, L"almost level", LINE_INFO());
        }

        TEST_METHOD(wearsDownAlikeAtAnySize)
        {
            // k times the time has no unit: the same shape at another scale
            auto parameters = smallLandscape();
            const auto small = generateGround(parameters);
            constexpr auto scale = static_cast<Float>(16);
            parameters.size *= Float2(scale);
            parameters.height *= scale;
            parameters.featureSize *= scale;
            const auto large = generateGround(parameters);
            forEachPoint(small, [&](ASizeT, ASizeT, const ASizeT at)
            {
                Assert::AreEqual(
                    small.getHeights()[at], large.getHeights()[at] / scale, static_cast<Float>(1e-3), L"alike",
                    LINE_INFO()
                );
            });
        }

        TEST_METHOD(theGroundIsNoSteeperThanItHolds)
        {
            auto parameters = smallLandscape();
            parameters.height = static_cast<Float>(6);
            for (const auto degrees : {20.0, 40.0, 60.0})
            {
                parameters.steepest = static_cast<Float>(degrees);
                const auto ground = generateGround(parameters);
                const auto slope = static_cast<Float>(std::tan(degrees * std::numbers::pi / 180.0));
                const auto& heights = ground.getHeights();
                forEachPoint(ground, [&](const ASizeT i, const ASizeT j, const ASizeT at)
                {
                    if (i == Zero<ASizeT>() || j == Zero<ASizeT>() || i + One<ASizeT>() == ground.getColumns()
                        || j + One<ASizeT>() == ground.getRows())
                    {
                        return;
                    }
                    // one way down (or up) at least
                    auto holds = false;
                    for (const auto row : {-1, 0, 1})
                    {
                        for (const auto column : {-1, 0, 1})
                        {
                            const auto next = static_cast<ASizeT>(
                                static_cast<std::ptrdiff_t>(at) + row * static_cast<std::ptrdiff_t>(ground.getStride())
                                + column
                            );
                            const auto distance = length(Float2(
                                ground.getXs()[at] - ground.getXs()[next], ground.getZs()[at] - ground.getZs()[next]
                            ));
                            holds |= next != at
                                && heights[at] - heights[next] <= slope * distance * static_cast<Float>(1.001);
                        }
                    }
                    Assert::IsTrue(holds, L"a slope that holds", LINE_INFO());
                });
            }
        }

        TEST_METHOD(sinksToTheSeaTowardsTheEdges)
        {
            auto parameters = smallLandscape();
            parameters.edge = static_cast<Float>(2);
            const auto ground = generateGround(parameters);
            forEachPoint(ground, [&](const ASizeT i, const ASizeT j, const ASizeT at)
            {
                if (i == Zero<ASizeT>() || j == Zero<ASizeT>() || i + One<ASizeT>() == ground.getColumns()
                    || j + One<ASizeT>() == ground.getRows())
                {
                    Assert::AreEqual(
                        Zero<Float>(), ground.getHeights()[at], static_cast<Float>(1e-5), L"the shore", LINE_INFO()
                    );
                }
            });
            Assert::IsTrue(ground.highest() > static_cast<Float>(0.3) * parameters.height, L"the land", LINE_INFO());
        }

        TEST_METHOD(takesEveryValue)
        {
            const auto check = [](const LandscapeParameters& parameters)
            {
                const auto ground = generateLandscape(parameters);
                forEachPoint(ground, [&](ASizeT, ASizeT, const ASizeT at)
                {
                    Assert::IsTrue(std::isfinite(ground.getHeights()[at]), L"a number", LINE_INFO());
                });
            };
            for (const auto resolution : {0u, 1u, 2u, 3u, 7u, 8u, 9u})
            {
                auto parameters = smallLandscape();
                parameters.resolution = resolution;
                check(parameters);
            }
            const auto with = [&](const auto& change)
            {
                auto parameters = smallLandscape();
                parameters.resolution = 40;
                change(parameters);
                check(parameters);
            };
            with([](auto& p) { p.height = Zero<Float>(); });
            with([](auto& p) { p.height = static_cast<Float>(-2); });
            with([](auto& p) { p.roughness = Zero<Float>(); });
            with([](auto& p) { p.roughness = static_cast<Float>(3); });
            with([](auto& p) { p.ridges = One<Float>(); });
            with([](auto& p) { p.warp = static_cast<Float>(10); });
            with([](auto& p) { p.featureSize = static_cast<Float>(1e-3); });
            with([](auto& p) { p.featureSize = static_cast<Float>(1e4); });
            with([](auto& p) { p.edge = static_cast<Float>(100); });
            with([](auto& p) { p.steepest = Zero<Float>(); });
            with([](auto& p) { p.erosion = static_cast<Float>(1e6); });
            with([](auto& p) { p.size = Float2(static_cast<Float>(1e-3), static_cast<Float>(50)); });
        }
    };
}
