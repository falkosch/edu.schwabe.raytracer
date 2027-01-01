#include "raytracing_tests.h"

#include <raytracing/shading/lens/DiffractionKernel.h>

#include <vectorization.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        using shading::ApertureShape;

        // The light of a lane from one distance of the middle to another: of each pixel the part of its square that
        // lies there (8 x 8 points)
        [[nodiscard]] double lightBetween(const DiffractionKernel& kernel, const double from, const double to,
                                          const ASizeT lane = 0)
        {
            constexpr auto Points = 8;
            auto sum = 0.0;
            const auto reach = static_cast<int>(kernel.getReach());
            for (auto up = -reach; up <= reach; ++up)
            {
                const auto& row = kernel.row(up);
                for (auto tap = Zero<ASizeT>(); tap < row.columns.size(); ++tap)
                {
                    const auto column = static_cast<double>(row.columns[tap]);
                    const auto middle = std::hypot(column, static_cast<double>(up));
                    auto inside = Points * Points;
                    if (middle < from + 1.0 || middle > to - 1.0)
                    {
                        inside = 0;
                        for (auto j = 0; j < Points; ++j)
                        {
                            for (auto i = 0; i < Points; ++i)
                            {
                                const auto distance = std::hypot(column + (i + 0.5) / Points - 0.5,
                                                                 up + (j + 0.5) / Points - 0.5);
                                inside += distance >= from && distance < to ? 1 : 0;
                            }
                        }
                    }
                    sum += static_cast<double>(row.weights[tap][lane]) * inside / (Points * Points);
                }
            }
            return sum;
        }

        // The share of Airy's pattern within the phase x: 1 - J0(x)^2 - J1(x)^2 (Rayleigh 1881)
        [[nodiscard]] double airyWithin(const double x)
        {
            const auto j0 = std::cyl_bessel_j(0.0, x);
            const auto j1 = std::cyl_bessel_j(1.0, x);
            return 1.0 - j0 * j0 - j1 * j1;
        }

        // The light of lane 0 in the pixels that lie from so many to so many pixels from the middle, along a row or a
        // column, whichever is more: a frame of whole pixels
        [[nodiscard]] double lightOfFrame(const DiffractionKernel& kernel, const int from, const int to)
        {
            auto sum = 0.0;
            const auto reach = static_cast<int>(kernel.getReach());
            for (auto up = -reach; up <= reach; ++up)
            {
                const auto& row = kernel.row(up);
                for (auto tap = Zero<ASizeT>(); tap < row.columns.size(); ++tap)
                {
                    if (const auto away = std::max(std::abs(row.columns[tap]), std::abs(up)); away >= from && away <= to)
                    {
                        sum += static_cast<double>(row.weights[tap][0]);
                    }
                }
            }
            return sum;
        }

        // Airy's light in that frame: circle by circle, what lies between two of them times the part of the circle
        // inside the frame
        [[nodiscard]] double airyInFrame(const double phase, const int from, const int to)
        {
            constexpr auto Step = 0.01;
            constexpr auto Angles = 512;
            const auto inner = from - 0.5;
            const auto outer = to + 0.5;
            auto sum = 0.0;
            auto within = airyWithin(phase * inner);
            for (auto radius = inner; radius < outer * std::numbers::sqrt2; radius += Step)
            {
                const auto next = airyWithin(phase * (radius + Step));
                const auto middle = radius + 0.5 * Step;
                auto inside = 0;
                for (auto index = 0; index < Angles; ++index)
                {
                    // (an eighth of the circle: the frame is the same in all of them)
                    const auto angle = (index + 0.5) / Angles * std::numbers::pi / 4.0;
                    const auto away = middle * std::cos(angle);
                    inside += away > inner && away <= outer ? 1 : 0;
                }
                sum += (next - within) * inside / Angles;
                within = next;
            }
            return sum;
        }

        // How many rays stand out around the middle: the runs of lit directions at 40 to 60 pixels, in steps of 3
        // degrees, which are wider than a pixel there
        [[nodiscard]] int raysOf(const DiffractionKernel& kernel)
        {
            constexpr auto Directions = 120;
            std::vector<double> light(Directions, 0.0);
            const auto reach = static_cast<int>(kernel.getReach());
            for (auto up = -reach; up <= reach; ++up)
            {
                const auto& row = kernel.row(up);
                for (auto tap = Zero<ASizeT>(); tap < row.columns.size(); ++tap)
                {
                    const auto column = static_cast<double>(row.columns[tap]);
                    if (const auto distance = std::hypot(column, static_cast<double>(up));
                        distance >= 40.0 && distance < 60.0)
                    {
                        const auto angle = std::atan2(static_cast<double>(up), column) + std::numbers::pi;
                        const auto direction = static_cast<int>(angle / (2.0 * std::numbers::pi) * Directions);
                        light[static_cast<ASizeT>(direction % Directions)] += static_cast<double>(row.weights[tap][0]);
                    }
                }
            }
            auto rays = 0;
            for (auto direction = 0; direction < Directions; ++direction)
            {
                const auto before = light[static_cast<ASizeT>((direction + Directions - 1) % Directions)];
                rays += light[static_cast<ASizeT>(direction)] > 0.0 && !(before > 0.0) ? 1 : 0;
            }
            return rays;
        }
    }

    TEST_CLASS(DiffractionKernelTest)
    {
    public:
        // The backlog item's measure: from 2 to 100 pixels the light of a round opening is Airy's within 10 %, in
        // frames of whole pixels around the middle (a pixel's light has no place within it). Airy's fringes are much
        // finer than a pixel here, as in an image: each pixel holds many
        TEST_METHOD(aRoundOpeningsLightIsAirysFrom2To100Pixels)
        {
            for (const auto phase : {20.0, 143.0})
            {
                const auto kernel = DiffractionKernel(ApertureShape(), Float8(static_cast<Float>(phase)), 150);
                for (const auto& [from, to] : {std::pair{2, 2}, {3, 4}, {5, 8}, {9, 16}, {17, 32}, {33, 64}, {65, 100}})
                {
                    const auto expected = airyInFrame(phase, from, to);
                    const auto light = lightOfFrame(kernel, from, to);
                    Logger::WriteMessage(std::format("phase {}: {} to {} pixels: {:.4e} for Airy's {:.4e}\n", phase,
                                                     from, to, light, expected).c_str());
                    Assert::AreEqual(expected, light, expected * 0.1, L"the frame's light", LINE_INFO());
                }
            }
        }

        // Beyond a distance r lies the perimeter per pi times the area times the phase there, whatever the shape
        TEST_METHOD(theLightBeyondADistanceGoesByThePerimeter)
        {
            constexpr auto Phase = 50.0;
            constexpr ASizeT Reach = 200;
            for (const auto blades : {0u, 3u, 6u, 7u})
            {
                const auto aperture = ApertureShape(blades);
                const auto kernel = DiffractionKernel(aperture, Float8(static_cast<Float>(Phase)), Reach);
                const auto sides = static_cast<double>(blades);
                const auto perimeter = blades == 0 ? 2.0 * std::numbers::pi : 2.0 * sides * std::sin(std::numbers::pi / sides);
                const auto strength = perimeter / (std::numbers::pi * static_cast<double>(aperture.area()) * Phase);
                Assert::AreEqual(strength,
                                 static_cast<double>(x1(DiffractionKernel::strengths(aperture, Float8(static_cast<Float>(Phase))))),
                                 strength * 1e-5, L"the strength", LINE_INFO());
                for (const auto distance : {4.5, 20.5, 80.5})
                {
                    // (what lies beyond the reach stays in the middle)
                    const auto expected = strength * (1.0 / distance - 1.0 / static_cast<double>(Reach));
                    Assert::AreEqual(expected, lightBetween(kernel, distance, 1e9), expected * 0.05,
                                     L"beyond the distance", LINE_INFO());
                }
                Assert::AreEqual(lightBetween(kernel, 0.0, 1e9), static_cast<double>(x1(kernel.scattered())), strength * 1e-3,
                                 L"all that leaves the middle", LINE_INFO());
            }
        }

        TEST_METHOD(sixBladesShowSixRaysAndSevenFourteen)
        {
            const auto phases = Float8(static_cast<Float>(100));
            for (const auto& [blades, rays] : {std::pair{3u, 6}, {4u, 4}, {5u, 10}, {6u, 6}, {7u, 14}, {8u, 8}})
            {
                const auto aperture = ApertureShape(blades);
                Assert::AreEqual(rays, raysOf(DiffractionKernel(aperture, phases, 64)), L"rays", LINE_INFO());
                Assert::AreEqual(static_cast<ASizeT>(rays), DiffractionKernel::rayCount(aperture), L"counted",
                                 LINE_INFO());
            }
            Assert::AreEqual(Zero<ASizeT>(), DiffractionKernel::rayCount(ApertureShape()), L"round", LINE_INFO());
        }

        // Longer waves are bent further: each lane by its own phase
        TEST_METHOD(eachWavelengthHasItsOwnSize)
        {
            auto phases = Float8(static_cast<Float>(40));
            phases[7] = static_cast<Float>(20);
            const auto kernel = DiffractionKernel(ApertureShape(6), phases, 64);
            const auto blue = lightBetween(kernel, 8.5, 1e9, 0);
            const auto red = lightBetween(kernel, 8.5, 1e9, 7);
            Assert::AreEqual(2.0, red / blue, 0.01, L"twice the wavelength, twice the light out there", LINE_INFO());
        }

        TEST_METHOD(aKernelWithoutReachKeepsAll)
        {
            const auto kernel = DiffractionKernel(ApertureShape(6), Float8(static_cast<Float>(40)), 0);
            Assert::IsTrue(allTrue(kernel.scattered() == Zero<Float8>()), L"nothing leaves", LINE_INFO());
            Assert::IsTrue(kernel.row(0).columns.empty(), L"no pixels", LINE_INFO());
        }

        // An opening smaller than the light's spread: no more than all of the light leaves the middle
        TEST_METHOD(noMoreThanAllOfTheLightLeaves)
        {
            for (const auto blades : {0u, 6u})
            {
                const auto kernel = DiffractionKernel(ApertureShape(blades), Float8(static_cast<Float>(0.05)), 64);
                const auto leaving = static_cast<double>(x1(kernel.scattered()));
                Assert::IsTrue(leaving > 0.5 && leaving <= 1.0 + 1e-4, L"most, at most all", LINE_INFO());
            }
        }

        // Freniere, Gregory and Hassler 1999, "Edge diffraction in Monte Carlo ray tracing": a ray that passes an edge
        // at the distance d is bent by a normally distributed angle of the deviation arctan(1 / (2 d k)). Rays over a
        // round opening, bent across its edge: the share beyond an angle falls off as the waves' does, and holds
        // sqrt(pi / 2) times as much, a quarter more (their method has no phases: it overestimates the far light)
        TEST_METHOD(bentRaysSpreadAsTheWavesDoAndAQuarterWider)
        {
            constexpr auto Radius = 5e-3; // (metres)
            constexpr auto Wavelength = 550e-9;
            const auto waveNumber = 2.0 * std::numbers::pi / Wavelength;
            for (const auto phase : {200.0, 1000.0, 5000.0})
            {
                // (the angle at which the opening's phase is that)
                const auto angle = phase / (waveNumber * Radius);
                // the rays by their distance from the edge, in even steps of its logarithm
                constexpr auto Steps = 20000;
                auto beyond = 0.0;
                const auto nearest = 1e-12;
                const auto ratio = std::pow(Radius / nearest, 1.0 / Steps);
                for (auto step = 0; step < Steps; ++step)
                {
                    const auto from = nearest * std::pow(ratio, step);
                    const auto to = from * ratio;
                    const auto distance = std::sqrt(from * to);
                    const auto deviation = std::atan(1.0 / (2.0 * distance * waveNumber));
                    // (the ring's share of the opening's area)
                    const auto share = ((Radius - from) * (Radius - from) - (Radius - to) * (Radius - to))
                        / (Radius * Radius);
                    beyond += share * std::erfc(angle / (std::numbers::sqrt2 * deviation));
                }
                const auto waves =
                    static_cast<double>(x1(DiffractionKernel::strengths(ApertureShape(), Float8(static_cast<Float>(phase)))));
                Logger::WriteMessage(std::format("phase {}: bent rays {:.4e}, waves {:.4e}, ratio {:.3f}\n", phase,
                                                 beyond, waves, beyond / waves).c_str());
                Assert::AreEqual(std::sqrt(std::numbers::pi / 2.0), beyond / waves, 0.03, L"a quarter more",
                                 LINE_INFO());
            }
        }
    };
}
