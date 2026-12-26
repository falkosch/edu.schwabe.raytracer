#include "raytracing/shading/fog/FogSpans.h"
#include "../../../stdafx.h"

#include "raytracing/shading/fog/FogVolumeLanes.h"

#include <algorithm>
#include <limits>

namespace raytracer
{
    FogSpans::FogSpans() noexcept
        : count(), opticalDepth(), froms(Uninitialized{}), tos(Uninitialized{}), depthsBefore(Uninitialized{}),
          lastLength(), lastShare(One<Float>())
    {
    }

    void FogSpans::add(const Float from, const Float to) noexcept
    {
        if (count < Capacity)
        {
            froms[count] = from;
            tos[count] = to;
            ++count;
            lastLength = to - from;
            return;
        }
        constexpr auto Last = Capacity - 1;
        tos[Last] = to;
        lastLength += to - from;
        lastShare = lastLength / std::max(to - froms[Last], std::numeric_limits<Float>::min());
    }

    Float8 FogSpans::sharesFrom(const Float8::VectorBoolType& reachedLast) const noexcept
    {
        return select(reachedLast, Float8(lastShare), One<Float8>());
    }

    void FogSpans::measure(
        const FogVolumeLanes& volume, const Float8& originHeights, const Float8& directionHeights
    ) noexcept
    {
        opticalDepth = Zero<Float>();
        for (auto first = Zero<ASizeT>(); first < count; first += Float8::SIZE)
        {
            // the lanes beyond the last part: empty ones
            for (auto index = count; index < first + Float8::SIZE; ++index)
            {
                froms[index] = Zero<Float>();
                tos[index] = Zero<Float>();
            }
            const auto depths = volume.opticalDepths(
                originHeights, directionHeights, FogStretch{froms.block(first), tos.block(first)}
            );
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                depthsBefore[first + lane] = opticalDepth;
                // (only a full list's last part may have a share below 1)
                opticalDepth += first + lane == Capacity - 1 ? depths[lane] * lastShare : depths[lane];
            }
        }
    }

    Float FogSpans::begin() const noexcept
    {
        return froms[0];
    }

    Float FogSpans::end() const noexcept
    {
        return tos[count - One<ASizeT>()];
    }

    Float FogSpans::fromOf(const ASizeT index) const noexcept
    {
        return froms[index];
    }

    Float FogSpans::toOf(const ASizeT index) const noexcept
    {
        return tos[index];
    }

    Float8 FogSpans::sharesAt(const Float8& distances) const noexcept
    {
        auto contained = distances < distances;
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            contained = contained | ((distances >= Float8(froms[index])) & (distances <= Float8(tos[index])));
        }
        return select(contained, sharesFrom(distances >= Float8(froms[count - One<ASizeT>()])), Zero<Float8>());
    }

    Float8 FogSpans::opticalDepthsTo(
        const FogVolumeLanes& volume, const Float8& originHeights, const Float8& directionHeights,
        const Float8& distances
    ) const noexcept
    {
        // the last part that begins before each distance, as far as the distance
        FogStretch stretch{Float8(froms[0]), Float8(tos[0])};
        auto before = Zero<Float8>();
        for (auto index = One<ASizeT>(); index < count; ++index)
        {
            const auto reached = distances >= Float8(froms[index]);
            stretch.from = select(reached, Float8(froms[index]), stretch.from);
            stretch.to = select(reached, Float8(tos[index]), stretch.to);
            before = select(reached, Float8(depthsBefore[index]), before);
        }
        stretch.to = min(stretch.to, distances);
        return multiplyAdd(
            volume.opticalDepths(originHeights, directionHeights, stretch),
            sharesFrom(distances >= Float8(froms[count - One<ASizeT>()])), before
        );
    }

    Float8 FogSpans::distancesAt(
        const FogVolumeLanes& volume, const Float8& originHeights, const Float8& directionHeights, const Float8& depths
    ) const noexcept
    {
        FogStretch stretch{Float8(froms[0]), Float8(tos[0])};
        auto before = Zero<Float8>();
        for (auto index = One<ASizeT>(); index < count; ++index)
        {
            const auto reached = depths >= Float8(depthsBefore[index]);
            stretch.from = select(reached, Float8(froms[index]), stretch.from);
            stretch.to = select(reached, Float8(tos[index]), stretch.to);
            before = select(reached, Float8(depthsBefore[index]), before);
        }
        return min(
            volume.distancesAt(
                originHeights, directionHeights, stretch.from,
                (depths - before) / sharesFrom(depths >= Float8(depthsBefore[count - One<ASizeT>()]))
            ),
            stretch.to
        );
    }
}
