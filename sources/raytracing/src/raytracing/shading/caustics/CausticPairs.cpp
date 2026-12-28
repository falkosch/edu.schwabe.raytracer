#include "raytracing/shading/caustics/CausticPairs.h"
#include "../../../stdafx.h"

#include "raytracing/scene/SceneObject.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/SceneShader.h"
#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/SpotLightGeometry.h"
#include "raytracing/shading/fog/LightFluence.h"

#include <shading/sampling.h>

#include <algorithm>
#include <limits>

namespace raytracer
{
    namespace
    {
        // The points of a caster's box by which a pair's light is guessed: fewer where there are many pairs
        constexpr ASizeT MostGuessPoints = 8;
        constexpr ASizeT GuessPoints = 32768;
        constexpr UInt_32 GuessSeed = 0xca00u;

        // The share of the second round's photons that go by the guess all the same: a pair whose first photons all got
        // lost may bring light
        constexpr auto GuessShare = static_cast<Float>(0.1);

        // The pair's flux through the box at one of its points, about: without shadows and the caster's part
        [[nodiscard]] Float guessedFlux(
            const CausticCaster& caster, const LightInfo& light, const bool traced, const UInt_32 seed,
            const ASizeT index
        ) noexcept
        {
            const auto xi = sequencePoint2D(seed, index);
            const auto point = caster.pointTowards(light, x(xi), y(xi));
            if (!(point.density > Zero<Float>()))
            {
                return Zero<Float>();
            }
            const auto pointSeed = deriveSeed(seed, static_cast<UInt_32>(index));
            Float8 xiX, xiY;
            sequencePoints2D(sequenceOffset2D(pointSeed), Zero<ASizeT>(), xiX, xiY);
            const auto fluence = LightFluence::sample(
                light, traced, point.position, xiX, xiY, sequencePoints1D(pointSeed, Zero<ASizeT>()), Half<Float>()
            );
            if (!(fluence.factor > Zero<Float>()))
            {
                return Zero<Float>();
            }
            const auto cosine = vectorization::abs(dot3(point.normal, fluence.direction));
            return fluence.factor * cosine / point.density;
        }
    }

    CausticPairs::CausticPairs(const SceneShader& scene, const std::span<const SpectralContext> contexts)
    {
        for (const auto* const node : scene.getFiniteObjects())
        {
            // (every node of a scene's tree is a scene's object; once per object and frame)
            const auto* const object = dynamic_cast<const SceneObject*>(node);
            if (object && object->getForm() && object->causticStrength() > Zero<Float>())
            {
                casters.emplace_back(*object);
            }
        }
        const auto& lights = scene.getLights();
        if (casters.empty() || lights.empty())
        {
            return;
        }
        for (auto light = Zero<ASizeT>(); light < lights.size(); ++light)
        {
            auto sum = Zero<Float>();
            for (const auto& context : contexts)
            {
                sum += horizontalSum(context.lightEmittance[light].data * context.visibility);
            }
            brightness.push_back(sum / static_cast<Float>(contexts.size()));
        }
        for (auto caster = Zero<ASizeT>(); caster < casters.size(); ++caster)
        {
            for (auto light = Zero<ASizeT>(); light < lights.size(); ++light)
            {
                pairs.push_back({static_cast<UInt_32>(caster), static_cast<UInt_32>(light), false});
                const auto& info = *lights[light];
                if (info.isSpot() && !info.spot->pointEmitter() && info.spot->hasReflector()
                    && max3(info.spot->hullReflectance) > Zero<Float>())
                {
                    pairs.push_back({static_cast<UInt_32>(caster), static_cast<UInt_32>(light), true});
                }
            }
        }

        auto weights = std::vector<Float>(pairs.size());
        const auto points = clamp(GuessPoints / pairs.size(), One<ASizeT>(), MostGuessPoints);
#pragma omp parallel for schedule(dynamic, 16)
        for (int i = 0; i < static_cast<int>(pairs.size()); ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            const auto& pair = pairs[index];
            const auto& caster = casters[pair.caster];
            const auto seed = deriveSeed(GuessSeed, static_cast<UInt_32>(index));
            auto flux = Zero<Float>();
            for (auto point = Zero<ASizeT>(); point < points; ++point)
            {
                flux += guessedFlux(caster, *lights[pair.light], pair.traced, seed, point);
            }
            const auto weight = flux * brightness[pair.light] * caster.strength();
            const auto isNumber = weight > Zero<Float>() && weight < std::numeric_limits<Float>::infinity();
            weights[index] = isNumber ? weight : Zero<Float>();
        }
        setShares(std::move(weights));
        picks.assign(pairs.size(), Zero<Float>());
    }

    void CausticPairs::setShares(std::vector<Float> weights)
    {
        sums.assign(weights.size() + One<ASizeT>(), Zero<Float>());
        for (auto i = Zero<ASizeT>(); i < weights.size(); ++i)
        {
            sums[i + One<ASizeT>()] = sums[i] + weights[i];
        }
        const auto total = sums.back();
        shares = std::move(weights);
        if (total > Zero<Float>())
        {
            for (auto& share : shares)
            {
                share /= total;
            }
        }
    }

    bool CausticPairs::empty() const noexcept
    {
        return sums.empty() || !(sums.back() > Zero<Float>());
    }

    bool CausticPairs::hasCasters() const noexcept
    {
        return !casters.empty();
    }

    const CausticPairs::Pair& CausticPairs::operator[](const ASizeT index) const noexcept
    {
        return pairs[index];
    }

    const CausticCaster& CausticPairs::casterOf(const Pair& pair) const noexcept
    {
        return casters[pair.caster];
    }

    CausticPairs::Pick CausticPairs::pick(const Float place) const noexcept
    {
        const auto found = std::upper_bound(sums.begin() + 1, sums.end(), place * sums.back());
        auto index = min(static_cast<ASizeT>(found - sums.begin()) - One<ASizeT>(), pairs.size() - One<ASizeT>());
        while (index > Zero<ASizeT>() && !(shares[index] > Zero<Float>()))
        {
            --index;
        }
        return {index, shares[index]};
    }

    void CausticPairs::learn(const std::span<const CausticPhoton> landed, const ASizeT sent, const ASizeT next)
    {
        finish(sent);
        // Per pair the photons' flux as each brings it, before it is shared among the picks, and their number: their
        // mean flux is what a photon of the pair brings where it lands per 1 / picks
        auto fluxes = std::vector<Float>(pairs.size());
        auto counts = std::vector<Float>(pairs.size());
        for (const auto& photon : landed)
        {
            fluxes[photon.pair] += horizontalSum(photon.flux.data);
            counts[photon.pair] +=
                static_cast<Float>(photon.wavelengths) / static_cast<Float>(spectral::SPECTRAL_SAMPLES);
        }
        auto weights = std::vector<Float>(pairs.size());
        auto total = Zero<Float>();
        for (auto i = Zero<ASizeT>(); i < pairs.size(); ++i)
        {
            weights[i] =
                counts[i] > Zero<Float>() ? fluxes[i] / counts[i] * brightness[pairs[i].light] : Zero<Float>();
            total += weights[i];
        }
        for (auto i = Zero<ASizeT>(); i < pairs.size(); ++i)
        {
            const auto learned = total > Zero<Float>() ? weights[i] / total : shares[i];
            weights[i] = GuessShare * shares[i] + (One<Float>() - GuessShare) * learned;
        }
        setShares(std::move(weights));
        finish(next);
    }

    Float CausticPairs::expectedPicks(const ASizeT pair) const noexcept
    {
        return picks[pair];
    }

    void CausticPairs::finish(const ASizeT sent) noexcept
    {
        for (auto i = Zero<ASizeT>(); i < pairs.size(); ++i)
        {
            picks[i] += static_cast<Float>(sent) * shares[i];
        }
    }
}
