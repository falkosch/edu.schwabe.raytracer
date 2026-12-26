#include "raytracing/shading/fog/FogRow.h"
#include "../../../stdafx.h"

#include <shading/henyey_greenstein.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace raytracer
{
    namespace
    {
        // The least a stratum counts, per the row's mean: the light and the density at its middle may be less than
        // elsewhere in it (a light's bounds are rough, wisps and soft edges)
        constexpr auto LeastWeight = static_cast<Float>(0.05);

        // Below this optical depth, the strata by the transmittance are even in the distance
        constexpr auto ThinDepth = static_cast<Float>(1e-3);
    }

    void FogRow::Lanes::set(const ASizeT lane, const FogRow& row, const ASizeT stratum) noexcept
    {
        begins[lane] = row.begins[stratum];
        scales[lane] = row.scales[stratum];
        firsts[lane] = row.firsts[stratum];
        ranges[lane] = row.ranges[stratum];
    }

    FogRow::Places FogRow::Lanes::at(const Float8& variables) const noexcept
    {
        Places places;
        const auto byDepth = scales < Zero<Float8>();
        // (branches: mostly all lanes are of one kind)
        if (!allTrue(byDepth))
        {
            Float8 sines, cosines;
            sincos(multiplyAdd(variables, ranges, firsts), sines, cosines);
            const auto tangents = sines / cosines;
            places.distances = multiplyAdd(tangents, scales, begins);
            places.steps = scales * ranges * multiplyAdd(tangents, tangents, One<Float8>());
        }
        if (anyTrue(byDepth))
        {
            const auto left = One<Float8>() - multiplyAdd(variables, ranges, firsts);
            places.distances = select(byDepth, begins + log(left) / scales, places.distances);
            places.steps = select(byDepth, -ranges / (scales * left), places.steps);
        }
        return places;
    }

    FogRow::Places FogRow::middles(const ASizeT firstStratum) const noexcept
    {
        Lanes lanes;
        lanes.begins = begins.block(firstStratum);
        lanes.scales = scales.block(firstStratum);
        lanes.firsts = firsts.block(firstStratum);
        lanes.ranges = ranges.block(firstStratum);
        return lanes.at(Half<Float8>());
    }

    std::array<ASizeT, FogWay::Segments::Capacity> FogRow::share(
        const LaneBlocks<FogWay::Segments::Capacity>& brought, const ASizeT count, ASizeT& strata
    ) noexcept
    {
        // (counts, one after the other: at most 16, mostly one)
        std::array<ASizeT, FogWay::Segments::Capacity> shares{};
        auto lit = Zero<ASizeT>();
        auto sum = Zero<Float>();
        auto most = Zero<ASizeT>();
        for (auto segment = Zero<ASizeT>(); segment < count; ++segment)
        {
            if (brought[segment] > Zero<Float>())
            {
                ++lit;
                sum += brought[segment];
                most = brought[segment] > brought[most] ? segment : most;
            }
        }
        strata = lit == Zero<ASizeT>() ? Zero<ASizeT>() : lit == One<ASizeT>() ? EvenStrata : MaxStrata;
        const auto spare = static_cast<Float>(strata - lit);
        auto left = strata;
        for (auto segment = Zero<ASizeT>(); segment < count; ++segment)
        {
            if (brought[segment] > Zero<Float>())
            {
                const auto part = std::min(brought[segment] / sum, One<Float>());
                shares[segment] = One<ASizeT>() + static_cast<ASizeT>(spare * part);
                left -= std::min(shares[segment], left);
            }
        }
        // what the rounding left
        shares[most] += left;
        return shares;
    }

    FogRow::FogRow(
        const FogLight& lightIn, const Fog& fog, const FogWay& way, const FogWay::Segments& segments, const Ray& ray,
        const std::span<const Float> albedos
    ) noexcept
        : light(&lightIn), weights(Uninitialized{}), begins(Uninitialized{}), scales(Uninitialized{}),
          firsts(Uninitialized{}), ranges(Uninitialized{})
    {
        auto from = way.from();
        auto to = way.to();
        if (segments.count == Zero<ASizeT>() || !lightIn.clip(ray, from, to))
        {
            return;
        }

        // The point of the ray nearest to the light's center, and how far off that is
        const auto toCenter = zeroW(lightIn.center - ray.origin);
        const auto nearest = lightIn.distant ? Zero<Float>() : dot3(toCenter, ray.direction);
        const auto across = toCenter - ray.direction * Float4(nearest);
        const auto distanceSquared = dot3(across, across);
        // (a ray through a point light: its light is as strong as wished near it, but not endless)
        const auto offset = std::max(
            vectorization::sqrt(distanceSquared + lightIn.sizeSquared), (to - from) * static_cast<Float>(1e-5)
        );

        // The segments where the light reaches: where the variable counts from, its first value and range over each,
        // its scale, and about how much light it brings, what it takes of the light from the ray's end times what the
        // light sends there on the mean
        LaneBlocks<FogWay::Segments::Capacity> segmentBegins(Uninitialized{});
        LaneBlocks<FogWay::Segments::Capacity> segmentScales(Uninitialized{});
        LaneBlocks<FogWay::Segments::Capacity> segmentFirsts(Uninitialized{});
        LaneBlocks<FogWay::Segments::Capacity> segmentRanges(Uninitialized{});
        LaneBlocks<FogWay::Segments::Capacity> brought(Uninitialized{});
        for (auto first = Zero<ASizeT>(); first < segments.count; first += Float8::SIZE)
        {
            const auto& segmentFroms = segments.froms.block(first);
            const auto& segmentTos = segments.tos.block(first);
            const auto froms = max(segmentFroms, Float8(from));
            const auto tos = min(segmentTos, Float8(to));
            const auto isLit = tos > froms;
            const auto lengths = select(isLit, tos - froms, One<Float8>());
            const auto lost = max(segments.losses.block(first), Float8(std::numeric_limits<Float>::min()));
            // (of the part that the light reaches)
            const auto depths = max(
                segments.depths.block(first) * lengths / max(segmentTos - segmentFroms, lengths), Float8(ThinDepth)
            );
            const auto passing = exp(-depths);
            segmentBegins.block(first) = froms;
            segmentScales.block(first) = -depths / lengths;
            segmentFirsts.block(first) = Zero<Float8>();
            segmentRanges.block(first) = One<Float8>() - passing;
            brought.block(first) = select(isLit, lost, Zero<Float8>());
            if (lightIn.distant)
            {
                continue;
            }
            // by the angle where the light's falloff varies by more than the transmittance
            const auto fromNearest = froms - Float8(nearest);
            const auto toNearest = tos - Float8(nearest);
            const auto least = max(max(fromNearest, -toNearest), Zero<Float8>());
            const auto most = max(abs(fromNearest), abs(toNearest));
            const auto offsetSquared = Float8(sqr(offset));
            const auto byAngle =
                multiplyAdd(least, least, offsetSquared) <= multiplyAdd(most, most, offsetSquared) * passing;
            const auto start = vectorization::atan2(Float8(offset), fromNearest);
            const auto range = vectorization::atan2(Float8(offset), toNearest) - start;
            segmentBegins.block(first) = select(byAngle, Float8(nearest), froms);
            segmentScales.block(first) = select(byAngle, Float8(offset), segmentScales.block(first));
            segmentFirsts.block(first) = select(byAngle, start, Zero<Float8>());
            segmentRanges.block(first) = select(byAngle, range, segmentRanges.block(first));
            const auto sent = max(lost * range / lengths, Float8(std::numeric_limits<Float>::min()));
            brought.block(first) = select(isLit & (range > Zero<Float8>()), sent, Zero<Float8>());
        }

        const auto shares = share(brought, segments.count, strata);
        auto stratum = Zero<ASizeT>();
        for (auto segment = Zero<ASizeT>(); segment < segments.count; ++segment)
        {
            const auto range = segmentRanges[segment] / static_cast<Float>(std::max(shares[segment], One<ASizeT>()));
            for (auto place = Zero<ASizeT>(); place < shares[segment]; ++place)
            {
                begins[stratum] = segmentBegins[segment];
                scales[stratum] = segmentScales[segment];
                firsts[stratum] = segmentFirsts[segment] + range * static_cast<Float>(place);
                ranges[stratum] = range;
                ++stratum;
            }
        }

        const auto isWeight = [](const Float value)
        {
            return value > Zero<Float>() && value < std::numeric_limits<Float>::infinity();
        };
        // (an environment's light comes from all directions: scattered evenly)
        const auto distantCosines = Float8(dot3(ray.direction, lightIn.axis));
        auto total = Zero<Float>();
        for (auto first = Zero<ASizeT>(); first < strata; first += Float8::SIZE)
        {
            const auto places = middles(first);
            auto cosines = distantCosines;
            auto sent = One<Float8>();
            if (!lightIn.distant)
            {
                // the light goes on towards the ray's origin: the cosine between its way and the one back along the ray
                const auto along = places.distances - Float8(nearest);
                const auto fromCenter = along * along + Float8(distanceSquared);
                cosines = -along / vectorization::sqrt(max(fromCenter, Float8(Epsilon<Float>())));
                sent = lightIn.sharesAt(ray, places.distances) / multiplyAdd(along, along, Float8(sqr(offset)));
            }
            auto scattered = Zero<Float8>();
            for (auto index = Zero<ASizeT>(); index < fog.count(); ++index)
            {
                scattered += way.smoothDensities(index, places.distances) * Float8(albedos[index])
                    * henyeyGreenstein(cosines, Float8(fog.volume(index).anisotropy));
            }
            const auto brings = scattered * way.smoothTransmittances(places.distances) * sent * places.steps;
            weights.block(first) = select(brings > Zero<Float8>(), brings, Zero<Float8>());
            total += horizontalSum(weights.block(first));
        }
        if (!isWeight(total))
        {
            strata = Zero<ASizeT>();
            return;
        }
        expected = total * lightIn.brightness;
        const auto least = Float8(LeastWeight * total / static_cast<Float>(strata));
        for (auto first = Zero<ASizeT>(); first < strata; first += Float8::SIZE)
        {
            weights.block(first) = max(weights.block(first), least) * Float8(lightIn.power);
            sum += horizontalSum(weights.block(first));
        }
    }
}
