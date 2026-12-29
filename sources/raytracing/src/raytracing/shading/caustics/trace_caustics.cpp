#include "raytracing/shading/caustics/trace_caustics.h"
#include "../../../stdafx.h"

#include "raytracing/RaytraceConfiguration.h"
#include "raytracing/RaytracerCache.h"
#include "raytracing/common/StatisticsCookie.h"
#include "raytracing/shading/SceneShader.h"
#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/caustics/CausticPairs.h"
#include "raytracing/shading/caustics/CausticPhotonTracer.h"

namespace raytracer
{
    namespace
    {
        // The photons a thread sends at a time, each chunk with a fresh shadow cache, as the image's tiles
        constexpr ASizeT ChunkSize = 256;

        // The first round's share of the photons: a quarter
        constexpr ASizeT FirstRoundShare = 4;
    }

    std::unique_ptr<CausticMap> traceCaustics(
        const RaytraceConfiguration& configuration, const std::span<const SpectralContext> contexts,
        const Float4& eye, const Float pixelAngle, const std::function<bool()>& cancelled,
        StatisticsCookie& statistics
    )
    {
        const auto& scene = *configuration.sceneShader;
        auto pairs = CausticPairs(scene, contexts);
        if (!pairs.hasCasters())
        {
            return nullptr;
        }
        const auto probe = [&scene](const Float4& from, const Float4& direction, const Float reach)
        {
            const auto ray =
                RayCast(Ray(from, direction), cullingOrientationToMask(Zero<Int>()), Zero<Size2>(), reach);
            auto hit = SceneIntersection();
            return !outOfReach(ray, scene.findAnyIntersection(ray, nullptr, hit));
        };
        const auto wavelengthStep = contexts.front().range.step();
        auto photons = CausticPhotonTree::Photons();
        if (pairs.empty())
        {
            return std::make_unique<CausticMap>(photons, eye, pixelAngle, probe, wavelengthStep);
        }

        // the photons from first to last, which go by the pairs' shares in turn: added in their order
        const auto send = [&](const ASizeT first, const ASizeT last)
        {
            const auto count = last - first;
            auto chunks = std::vector<CausticPhotonTree::Photons>((count + ChunkSize - One<ASizeT>()) / ChunkSize);
#pragma omp parallel
            {
                auto cache = RaytracerCache(configuration);
                auto* const before = StatisticsCookie::current;
                StatisticsCookie::current = &cache.statistics;
                auto tracer = CausticPhotonTracer(scene, contexts, pairs, cache);
#pragma omp for schedule(dynamic, 1)
                for (int chunk = 0; chunk < static_cast<int>(chunks.size()); ++chunk)
                {
                    if (cancelled())
                    {
                        continue;
                    }
                    cache.resetShadowCache();
                    // (the thread's own list: the chunks' lie side by side, and each photon would write to one)
                    auto landed = CausticPhotonTree::Photons();
                    landed.reserve(ChunkSize);
                    const auto from = static_cast<ASizeT>(chunk) * ChunkSize;
                    for (auto photon = from; photon < min(from + ChunkSize, count); ++photon)
                    {
                        const auto place =
                            (static_cast<Float>(photon) + Half<Float>()) / static_cast<Float>(count);
                        tracer.send(first + photon, pairs.pick(place).pair, landed);
                    }
                    chunks[static_cast<ASizeT>(chunk)] = std::move(landed);
                }
#pragma omp critical
                {
                    statistics.merge(cache.statistics);
                }
                StatisticsCookie::current = before;
            }
            auto total = photons.size();
            for (const auto& landed : chunks)
            {
                total += landed.size();
            }
            photons.reserve(total);
            for (const auto& landed : chunks)
            {
                photons.insert(photons.end(), landed.begin(), landed.end());
            }
        };

        const auto firstRound = max(configuration.causticPhotons / FirstRoundShare, One<ASizeT>());
        const auto secondRound = max(configuration.causticPhotons, firstRound) - firstRound;
        send(Zero<ASizeT>(), firstRound);
        pairs.learn(photons, firstRound, secondRound);
        if (secondRound > Zero<ASizeT>())
        {
            send(firstRound, firstRound + secondRound);
        }
        if (cancelled())
        {
            return nullptr;
        }
        for (auto& photon : photons)
        {
            photon.flux = photon.flux * (One<Float>() / pairs.expectedPicks(photon.pair));
        }
        // (of millions of photons the map takes longer than sending them)
        auto map = std::make_unique<CausticMap>(photons, eye, pixelAngle, probe, wavelengthStep, cancelled);
        return cancelled() ? nullptr : std::move(map);
    }
}
