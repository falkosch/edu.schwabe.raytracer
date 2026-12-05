#include "raytracing/shading/PointLightLanes.h"
#include "../../stdafx.h"

#include "raytracing/geometry/SceneIntersection.h"
#include "raytracing/shading/LightInfo.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        // the smallest cosine to a spot's axis the slopes divide by
        constexpr auto MinAxisCosine = static_cast<Float>(1e-12);
    }

    PointLightLanes::Block::Block() noexcept
        : positions(), emittanceSums(Zero<Float8>()), axes(), tangentsU(), tangentsV(), lengths(Zero<Float8>()),
          shutterHalfU(Zero<Float8>()), shutterHalfV(Zero<Float8>()), honeycombSlopes(Zero<Float8>()),
          spotFlags(Zero<Float8>()), discFlags(Zero<Float8>()), plain(), spots()
    {
    }

    PointLightLanes::PointLightLanes() noexcept : blocks()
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
            Float3 axes[BlockSize];
            Float3 tangentsU[BlockSize];
            Float3 tangentsV[BlockSize];
            alignas(YMM_ALIGNMENT) Float lengths[BlockSize];
            alignas(YMM_ALIGNMENT) Float shutterHalfU[BlockSize];
            alignas(YMM_ALIGNMENT) Float shutterHalfV[BlockSize];
            alignas(YMM_ALIGNMENT) Float honeycombSlopes[BlockSize];
            alignas(YMM_ALIGNMENT) Float spotFlags[BlockSize];
            alignas(YMM_ALIGNMENT) Float discFlags[BlockSize];
            auto& block = blocks[first / BlockSize];
            for (auto lane = Zero<ASizeT>(); lane < BlockSize; ++lane)
            {
                emittanceSums[lane] = Zero<Float>();
                lengths[lane] = Zero<Float>();
                shutterHalfU[lane] = Zero<Float>();
                shutterHalfV[lane] = Zero<Float>();
                honeycombSlopes[lane] = Zero<Float>();
                spotFlags[lane] = Zero<Float>();
                discFlags[lane] = Zero<Float>();
                if (first + lane >= lights.size())
                {
                    continue;
                }
                const auto& light = *lights[first + lane];
                // a spot's point emitter behind a plain shutter (no tilt, lens or barn doors)
                const auto pointSpot = light.isSpot() && light.spot->pointEmitter() && !light.spot->extended();
                if (light.isBox() || light.isDirectional() || light.radius > Zero<Float>() || light.isShape()
                    || light.isForm() || light.isPhotometric() || (light.isSpot() && !pointSpot))
                {
                    continue;
                }
                positions[lane] = convert<Float3>(light.position);
                emittanceSums[lane] = horizontalSum(lightEmittance[first + lane].data);
                block.plain |= One<UInt_32>() << lane;
                if (!pointSpot)
                {
                    continue;
                }
                const auto& spot = *light.spot;
                positions[lane] = convert<Float3>(light.position + spot.emitterOffset());
                axes[lane] = convert<Float3>(spot.axis);
                tangentsU[lane] = convert<Float3>(spot.tangentU);
                tangentsV[lane] = convert<Float3>(spot.tangentV);
                lengths[lane] = spot.length;
                const auto disc = spot.shutterShape == SpotShape::Disc;
                shutterHalfU[lane] = x(spot.shutterHalfSize);
                shutterHalfV[lane] = disc ? x(spot.shutterHalfSize) : y(spot.shutterHalfSize);
                honeycombSlopes[lane] = spot.honeycombSlope;
                spotFlags[lane] = One<Float>();
                discFlags[lane] = disc ? One<Float>() : Zero<Float>();
                block.spots |= One<UInt_32>() << lane;
            }
            block.positions = Float3x8(positions);
            block.emittanceSums = Float8(emittanceSums);
            block.axes = Float3x8(axes);
            block.tangentsU = Float3x8(tangentsU);
            block.tangentsV = Float3x8(tangentsV);
            block.lengths = Float8(lengths);
            block.shutterHalfU = Float8(shutterHalfU);
            block.shutterHalfV = Float8(shutterHalfV);
            block.honeycombSlopes = Float8(honeycombSlopes);
            block.spotFlags = Float8(spotFlags);
            block.discFlags = Float8(discFlags);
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

    UInt_32 PointLightLanes::spotLanes(const ASizeT firstLight) const noexcept
    {
        assert(firstLight % BlockSize == Zero<ASizeT>());
        return blocks[firstLight / BlockSize].spots;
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
        result.shadowDistances = result.distances;
        auto unlit = behind | (result.diffuseIntensities < cutoff);
        if (block.spots != Zero<UInt_32>())
        {
            // a spot's point emitter: its cosine to the axis and the direction's slopes along the tangents, the line
            // from it through the intersection crossing the shutter's plane at length times the slopes, the honeycomb
            // passing by the slopes (SpotLightGeometry::pointEmitterFactor lane-wise); its shadow ray ends at the
            // shutter, length per the cosine before the emitter
            const auto fromEmitters = -result.directions;
            const auto cosines = dot(fromEmitters, block.axes);
            const auto divisors = max(cosines, Float8(MinAxisCosine));
            const auto slopesU = dot(fromEmitters, block.tangentsU) / divisors;
            const auto slopesV = dot(fromEmitters, block.tangentsV) / divisors;
            const auto crossingsU = block.lengths * slopesU;
            const auto crossingsV = block.lengths * slopesV;
            const auto inDisc = sqr(crossingsU) + sqr(crossingsV) <= sqr(block.shutterHalfU);
            const auto inRectangle = (vectorization::abs(crossingsU) <= block.shutterHalfU)
                & (vectorization::abs(crossingsV) <= block.shutterHalfV);
            const auto open = (block.shutterHalfU > Zero<Float8>()) & (block.shutterHalfV > Zero<Float8>());
            const auto inFront = result.distances * cosines > block.lengths;
            const auto discs = block.discFlags > Zero<Float8>();
            const auto passes = ((discs & inDisc) | (~discs & inRectangle)) & open & inFront;
            const auto honeycomb =
                max(negativeMultiplyAdd(block.honeycombSlopes, vectorization::abs(slopesU), One<Float8>()), Zero<Float8>())
                * max(negativeMultiplyAdd(block.honeycombSlopes, vectorization::abs(slopesV), One<Float8>()),
                      Zero<Float8>());
            const auto factors = select(passes, cosines * honeycomb, Zero<Float8>());
            const auto isSpot = block.spotFlags > Zero<Float8>();
            result.attenuatedDiffuseIntensities = select(
                isSpot, result.attenuatedDiffuseIntensities * factors, result.attenuatedDiffuseIntensities
            );
            result.shadowDistances = select(isSpot, result.distances - block.lengths / divisors, result.distances);
            unlit = unlit | (isSpot & (factors <= Zero<Float8>()));
        }
        result.pickWeights = result.attenuatedDiffuseIntensities * block.emittanceSums;
        unlit = unlit | (result.attenuatedDiffuseIntensities < cutoff);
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
