#include "raytracing/shading/PointLightLanes.h"
#include "../../stdafx.h"

#include "raytracing/geometry/SceneIntersection.h"
#include "raytracing/shading/LightInfo.h"

#include <cassert>

namespace raytracer
{
    PointLightLanes::Block::Block() : positions(), emittanceSums(Zero<Float8>()), plain()
    {
    }

    PointLightLanes::PointLightLanes() : blocks()
    {
    }

    PointLightLanes::PointLightLanes(
        const std::vector<std::unique_ptr<LightInfo>>& lights, const SpectrumList& lightEmittance
    )
        : blocks((lights.size() + BlockSize - One<ASizeT>()) / BlockSize)
    {
        assert(lightEmittance.size() == lights.size());
        for (auto first = Zero<ASizeT>(); first < lights.size(); first += BlockSize)
        {
            Float3 positions[BlockSize];
            alignas(YMM_ALIGNMENT) Float emittanceSums[BlockSize];
            auto& block = blocks[first / BlockSize];
            for (auto lane = Zero<ASizeT>(); lane < BlockSize; ++lane)
            {
                emittanceSums[lane] = Zero<Float>();
                if (first + lane >= lights.size())
                {
                    continue;
                }
                const auto& light = *lights[first + lane];
                if (light.isBox() || light.isDirectional() || light.radius > Zero<Float>())
                {
                    continue;
                }
                positions[lane] = convert<Float3>(light.position);
                emittanceSums[lane] = horizontalSum(lightEmittance[first + lane].data);
                block.plain |= One<UInt_32>() << lane;
            }
            block.positions = Float3x8(positions);
            block.emittanceSums = Float8(emittanceSums);
        }
    }

    bool PointLightLanes::isPlain(const ASizeT lightIndex) const noexcept
    {
        return ((blocks[lightIndex / BlockSize].plain >> (lightIndex % BlockSize)) & One<UInt_32>()) != Zero<UInt_32>();
    }

    bool PointLightLanes::anyPlain(const ASizeT firstLight) const noexcept
    {
        assert(firstLight % BlockSize == Zero<ASizeT>());
        return blocks[firstLight / BlockSize].plain != Zero<UInt_32>();
    }

    PointLightLanes::Incidence PointLightLanes::incidence(
        const ASizeT firstLight, const SceneIntersection& intersection, const Float4& adaptedVisibilityCutoff
    ) const noexcept
    {
        assert(firstLight % BlockSize == Zero<ASizeT>());
        const auto& block = blocks[firstLight / BlockSize];
        const auto cutoff = Float8(x(adaptedVisibilityCutoff));
        const auto toLights = block.positions - Float3x8(convert<Float3>(intersection.vertex));
        const auto distancesSquared = dot(toLights, toLights);
        auto result = Incidence();
        result.distances = vectorization::sqrt(distancesSquared);
        result.directions = toLights / result.distances;
        const auto behind = dot(result.directions, convert<Float3>(intersection.surfaceNormal)) < Zero<Float8>();
        result.diffuseIntensities = dot(result.directions, convert<Float3>(intersection.smoothedNormal));
        result.attenuatedDiffuseIntensities = result.diffuseIntensities / distancesSquared;
        result.pickWeights = result.attenuatedDiffuseIntensities * block.emittanceSums;
        const auto unlit =
            behind | (result.diffuseIntensities < cutoff) | (result.attenuatedDiffuseIntensities < cutoff);
        result.lit = ~static_cast<UInt_32>(isNegative(unlit)) & block.plain;
        return result;
    }

    UInt_32 PointLightLanes::pickWeights(
        const ASizeT firstLight, const SceneIntersection& intersection, const Float4& adaptedVisibilityCutoff,
        Float* const weights
    ) const noexcept
    {
        const auto lights = incidence(firstLight, intersection, adaptedVisibilityCutoff);
        store(lights.pickWeights, weights);
        return lights.lit;
    }
}
