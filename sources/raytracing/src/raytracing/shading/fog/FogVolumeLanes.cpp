#include "raytracing/shading/fog/FogVolumeLanes.h"
#include "../../../stdafx.h"

#include "raytracing/shading/fog/FogVolume.h"

#include <limits>

namespace raytracer
{
    namespace
    {
        // Below this change of the height per falloff height, the density in the middle of a ray's part stands for it:
        // within 2e-5 of the closed form, whose difference of two exponentials would cancel into rounding
        constexpr auto LevelBelow = static_cast<Float>(0.02);

        // Below this change of the height per falloff height, a distance is the depth per the density where it begins:
        // within 5e-4
        constexpr auto InverseLevelBelow = static_cast<Float>(1e-3);

        // In place of a direction of 0 across a box: far beyond any reach, and no 0 / 0
        constexpr auto SmallestSlope = static_cast<Float>(1e-30);
    }

    void FogVolumeLanes::set(const ASizeT lane, const FogVolume& volume) noexcept
    {
        extinctions[lane] = volume.isVisible() ? One<Float>() / volume.distance : Zero<Float>();
        baseHeights[lane] = volume.baseHeight;
        const auto falls = volume.falloffHeight > Zero<Float>();
        falloffHeights[lane] = falls ? volume.falloffHeight : Zero<Float>();
        falloffRates[lane] = falls ? One<Float>() / volume.falloffHeight : Zero<Float>();
        falling |= falls;

        const auto bounds = volume.shape != FogShape::Everywhere;
        const auto soft = bounds && volume.softness > Zero<Float>();
        edgeRates[lane] = soft ? One<Float>() / volume.softness : Zero<Float>();
        softEdged |= soft;

        boxes[lane] = volume.shape == FogShape::Box ? One<Float>() : Zero<Float>();
        ellipsoids[lane] = volume.shape == FogShape::Ellipsoid ? One<Float>() : Zero<Float>();
        if (!bounds || !volume.isVisible())
        {
            return;
        }
        bounded = true;
        // the rows of the transpose are the volume's axes
        const auto axes = transpose(volume.orientation);
        const auto place = [lane](Float3x8& lanes, const Float4& value)
        {
            lanes.soaX[lane] = x(value);
            lanes.soaY[lane] = y(value);
            lanes.soaZ[lane] = z(value);
        };
        place(centers, volume.center);
        place(axesU, axes.row0 / xxxx(volume.halfExtents));
        place(axesV, axes.row1 / yyyy(volume.halfExtents));
        place(axesW, axes.row2 / zzzz(volume.halfExtents));
    }

    FogVolumeLanes FogVolumeLanes::broadcast(const ASizeT lane) const noexcept
    {
        const auto all = [lane](const Float3x8& lanes) { return Float3x8(aos(lanes, lane)); };
        FogVolumeLanes result;
        result.extinctions = Float8(extinctions[lane]);
        result.baseHeights = Float8(baseHeights[lane]);
        result.falloffRates = Float8(falloffRates[lane]);
        result.falloffHeights = Float8(falloffHeights[lane]);
        result.centers = all(centers);
        result.axesU = all(axesU);
        result.axesV = all(axesV);
        result.axesW = all(axesW);
        result.edgeRates = Float8(edgeRates[lane]);
        result.boxes = Float8(boxes[lane]);
        result.ellipsoids = Float8(ellipsoids[lane]);
        result.bounded = boxes[lane] + ellipsoids[lane] > Zero<Float>();
        result.falling = falloffRates[lane] > Zero<Float>();
        result.softEdged = edgeRates[lane] > Zero<Float>();
        return result;
    }

    Float3x8 FogVolumeLanes::inside(const Float3x8& vectors) const noexcept
    {
        return Float3x8(dot(axesU, vectors), dot(axesV, vectors), dot(axesW, vectors));
    }

    FogStretch FogVolumeLanes::cross(
        const Float3x8& origins, const Float3x8& directions, const Float8& reaches
    ) const noexcept
    {
        FogStretch stretch{Zero<Float8>(), reaches};
        if (!bounded)
        {
            return stretch;
        }
        const auto origin = inside(origins - centers);
        const auto direction = inside(directions);

        // the cube: between the last entry and the first exit of its three slabs
        const auto slab = [&stretch](const Float8& from, const Float8& slope, const Float8& counts)
        {
            const auto perSlope =
                One<Float8>() / select(abs(slope) < Float8(SmallestSlope), Float8(SmallestSlope), slope);
            const auto one = (NegativeOne<Float8>() - from) * perSlope;
            const auto other = (One<Float8>() - from) * perSlope;
            const auto inLane = counts > Zero<Float8>();
            stretch.from = select(inLane, max(stretch.from, min(one, other)), stretch.from);
            stretch.to = select(inLane, min(stretch.to, max(one, other)), stretch.to);
        };
        slab(origin.soaX, direction.soaX, boxes);
        slab(origin.soaY, direction.soaY, boxes);
        slab(origin.soaZ, direction.soaZ, boxes);

        // the unit sphere: half the chord to either side of the point nearest to its middle
        const auto round = ellipsoids > Zero<Float8>();
        const auto slopes = select(round, dot(direction, direction), One<Float8>());
        const auto nearest = -dot(origin, direction) / slopes;
        const auto closest = multiplyAdd(direction, nearest, origin);
        const auto halfSquared = (One<Float8>() - dot(closest, closest)) / slopes;
        const auto half = sqrt(max(halfSquared, Zero<Float8>()));
        stretch.from = select(round, max(stretch.from, nearest - half), stretch.from);
        stretch.to = select(round, min(stretch.to, nearest + half), stretch.to);
        return stretch;
    }

    Float8 FogVolumeLanes::opticalDepths(
        const Float8& originHeights, const Float8& directionHeights, const FogStretch& stretch
    ) const noexcept
    {
        const auto lengths = max(stretch.to - stretch.from, Zero<Float8>());
        if (!falling)
        {
            return extinctions * lengths;
        }
        // The heights over the base at the part's ends. Below it the integral of the density over the height is the
        // height, above it (1 - exp(-rate height)) / rate; its difference per the ray's slope is the integral along it
        const auto starts = multiplyAdd(directionHeights, stretch.from, originHeights - baseHeights);
        const auto rises = directionHeights * lengths;
        const auto ends = starts + rises;
        const auto densityAt = [this](const Float8& heights)
        {
            return exp(-falloffRates * max(heights, Zero<Float8>()));
        };
        const auto below = min(ends, Zero<Float8>()) - min(starts, Zero<Float8>());
        const auto above = (densityAt(starts) - densityAt(ends)) * falloffHeights;
        const auto level = abs(falloffRates * rises) < Float8(LevelBelow);
        const auto slanted = (below + above) / select(level, One<Float8>(), directionHeights);
        const auto middle = densityAt(multiplyAdd(rises, Half<Float8>(), starts)) * lengths;
        return extinctions * max(select(level, middle, slanted), Zero<Float8>());
    }

    Float8 FogVolumeLanes::distancesAt(
        const Float8& originHeights, const Float8& directionHeights, const Float8& from, const Float8& depths
    ) const noexcept
    {
        // the way through the full density that has the depth
        const auto ways = depths / extinctions;
        if (!falling)
        {
            return from + ways;
        }
        const auto starts = multiplyAdd(directionHeights, from, originHeights - baseHeights);
        const auto densities = exp(-falloffRates * max(starts, Zero<Float8>()));
        const auto rises = falloffRates * directionHeights * ways;
        const auto level = abs(rises) < Float8(InverseLevelBelow) * densities;
        // The density where the depth is reached: less by the rate times the integral over the height, which counts
        // from the base down as the height itself (1 - rate height, above 1 there)
        const auto reached =
            select(starts < Zero<Float8>(), negativeMultiplyAdd(falloffRates, starts, One<Float8>()), densities)
            - rises;
        const auto below = One<Float8>() - reached;
        const auto above = -log(max(reached, Float8(std::numeric_limits<Float>::min())));
        const auto heights = select(reached >= One<Float8>(), below, above) * falloffHeights;
        return from
            + select(
                level, ways / max(densities, Float8(std::numeric_limits<Float>::min())),
                (heights - starts) / select(level, One<Float8>(), directionHeights)
            );
    }

    Float8 FogVolumeLanes::heightShares(const Float8& heights) const noexcept
    {
        return falling ? exp(-falloffRates * max(heights - baseHeights, Zero<Float8>())) : One<Float8>();
    }

    Float8 FogVolumeLanes::softEdge(const Float8& depths) noexcept
    {
        const auto depth = clamp(depths, Zero<Float8>(), One<Float8>());
        return depth * depth * negativeMultiplyAdd(Two<Float8>(), depth, Float8(static_cast<Float>(3)));
    }

    Float8 FogVolumeLanes::edgeShares(const Float3x8& points) const noexcept
    {
        if (!softEdged)
        {
            return One<Float8>();
        }
        const auto point = inside(points - centers);
        const auto inBox = max(max(abs(point.soaX), abs(point.soaY)), abs(point.soaZ));
        const auto radius = select(ellipsoids > Zero<Float8>(), sqrt(dot(point, point)), inBox);
        return select(
            edgeRates > Zero<Float8>(), softEdge((One<Float8>() - radius) * edgeRates), One<Float8>()
        );
    }
}
