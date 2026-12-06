#include "raytracing/geometry/forms/Lathe.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/closest_approach.h"
#include "raytracing/geometry/forms/cylinder_coordinates.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <initializer_list>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;

        // A piece's inner side on the axis
        constexpr auto NoSegment = static_cast<UInt_32>(0xFFFFFFFF);

        // A bound's surface: a segment's cone with its normal away from the axis (the solid inside the cone) or towards
        // it, or a height's plane with its normal down (the solid above it) or up
        constexpr auto PlaneFlag = static_cast<UInt_32>(0x80000000);

        [[nodiscard]] UInt_32 coneSurface(const UInt_32 segment, const bool towardsAxis) noexcept
        {
            return segment << 1 | (towardsAxis ? 1u : 0u);
        }

        [[nodiscard]] UInt_32 planeSurface(const ASizeT height, const bool up) noexcept
        {
            return PlaneFlag | static_cast<UInt_32>(height) << 1 | (up ? 1u : 0u);
        }

        const Float8 SignBit{NegativeZero<Float8>()};

        // Added to a divisor, it changes none but 0
        const Float8 Nudge{static_cast<Float>(1e-12)};

        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};

        // Spans whose gap is within so many epsilons of the ray's distances and the lathe's extent along it are one:
        // where the profile turns at a point, the cones on both sides round differently
        const auto MergeTolerance = static_cast<Float>(32) * Epsilon<Float>();

        // A ray that starts on the lathe starts at its bound nearest to its origin within this part of its extent
        constexpr auto OwnTolerance = static_cast<Float>(1e-4);

        // The costs of the spans' merge and of each block of pieces (intersection_benchmarks.cpp: a lathe of one block
        // takes 150 to 185 cycles with its hit record, of four 255 to 295, a sphere 85 to 88 where its own test takes
        // 18)
        constexpr auto MergeCosts = static_cast<Float>(60);
        constexpr auto BlockCosts = static_cast<Float>(37);

        // An edge of the closed profile: a segment's index where it has a surface, NoSegment on the axis
        struct Edge
        {
            Float2 from;
            Float2 to;
            UInt_32 segment;
        };

        // A piece before its block: its band's heights (indices) and its cones' edges
        struct Piece
        {
            ASizeT low;
            ASizeT high;
            ASizeT outer;
            ASizeT inner;
        };

        [[nodiscard]] bool onAxis(const Float2& from, const Float2& to) noexcept
        {
            return x(from) == Zero<Float>() && x(to) == Zero<Float>();
        }

        // The radius of a slanted edge at the height
        [[nodiscard]] Float radiusAt(const Edge& edge, const Float height) noexcept
        {
            const auto share = (height - y(edge.from)) / (y(edge.to) - y(edge.from));
            return x(edge.from) + share * (x(edge.to) - x(edge.from));
        }

        // The height where two edges cross each other inside both, if they do
        [[nodiscard]] bool crossingHeight(const Edge& a, const Edge& b, Float& heightOut) noexcept
        {
            const auto alongA = a.to - a.from;
            const auto alongB = b.to - b.from;
            const auto between = b.from - a.from;
            const auto denominator = x(alongA) * y(alongB) - y(alongA) * x(alongB);
            if (denominator == Zero<Float>())
            {
                return false;
            }
            const auto onA = (x(between) * y(alongB) - y(between) * x(alongB)) / denominator;
            const auto onB = (x(between) * y(alongA) - y(between) * x(alongA)) / denominator;
            if (!(onA > Zero<Float>() && onA < One<Float>() && onB > Zero<Float>() && onB < One<Float>()))
            {
                return false;
            }
            heightOut = y(a.from) + onA * y(alongA);
            return true;
        }

        // The normal at a point where two segments meet, by their normals: their mean where they turn by less than the
        // smoothing angle, else the segment's own
        [[nodiscard]] Float2
        jointNormal(const Float2& own, const Float2& neighbour, const Float smoothingCosine) noexcept
        {
            return dot(own, neighbour) >= smoothingCosine ? normalize(own + neighbour) : own;
        }

        // The normal at a point on the axis: along it where the segment and its mirror image across the axis turn by
        // less than the smoothing angle
        [[nodiscard]] Float2 axisNormal(const Float2& own, const Float smoothingCosine) noexcept
        {
            const auto mirrored = own * Float2(NegativeOne<Float>(), One<Float>());
            return dot(own, mirrored) >= smoothingCosine
                ? Float2(Zero<Float>(), y(own) < Zero<Float>() ? NegativeOne<Float>() : One<Float>())
                : own;
        }

        // The span of a ray's line inside the nappe of positive radii of the cones in lanes, their radii along y as
        // m + k y (offsets m, slopes k): x > y where it misses; from the ray's start, shifted to where it comes nearest
        // to the center (its height oy and its direction's dy there, a0, b0 and c0 the parts of x^2 + z^2 along it)
        void coneSpans(
            const Float8& offsets, const Float8& slopes, const Float8& oy, const Float8& dy, const Float8& a0,
            const Float8& b0, const Float8& c0, const Float8& shifts, Float8& entriesOut, Float8& exitsOut
        ) noexcept
        {
            // the radius w = m + k y runs from m + k oy along k dy: inside where x^2 + z^2 - w^2, the quadratic
            // a t^2 + 2 b t + c, is at most 0. The least nudge off 0 gives a ray along the side (a = 0) its other
            // crossing far away.
            const auto from = multiplyAdd(slopes, oy, offsets);
            const auto along = slopes * dy;
            const auto a = negativeMultiplyAdd(along, along, a0) + Nudge;
            const auto b = negativeMultiplyAdd(from, along, b0);
            const auto c = negativeMultiplyAdd(from, from, c0);
            const auto discriminant = multiplySub(b, b, a * c);
            const auto root = sqrt(max(discriminant, Zero<Float8>()));
            const auto q = b + (root | (b & SignBit));
            const auto first = shifts - q / a;
            const auto second = shifts - c / (q + Nudge);
            const auto nearer = min(first, second);
            const auto farther = max(first, second);

            // A ray steeper than the side (a < 0) is inside the nappe from its second crossing on where it runs along
            // the nappe as that widens, or up to its first one; a shallower one between its crossings, if any.
            const auto steep = a < Zero<Float8>();
            const auto widening = along > Zero<Float8>();
            const auto missed = discriminant < Zero<Float8>();
            entriesOut = select(
                steep, select(widening, farther, NegativeInfinity<Float8>()), select(missed, Infinity<Float8>(), nearer)
            );
            exitsOut = select(
                steep, select(widening, Infinity<Float8>(), nearer),
                select(missed, NegativeInfinity<Float8>(), farther)
            );
        }
    }

    struct Lathe::Spans
    {
        struct Bound
        {
            Float distance;
            UInt_32 surface;
        };

        struct Span
        {
            Bound entry;
            Bound exit;
        };

        // Each span has two of the line's crossings with the segments' surfaces, a segment's cone two at most
        static constexpr ASizeT Capacity = 2 * (MaxPoints + 2);

        Span spans[Capacity];
        ASizeT count{};

        // From here on, spans may be missing: positive infinity where all fitted
        Float knownUntil{Infinity<Float>()};

        // Adds a span, merged with those it overlaps or touches within the tolerance
        void add(Span span, const Float tolerance) noexcept
        {
            auto first = Zero<ASizeT>();
            while (first < count && spans[first].exit.distance + tolerance < span.entry.distance)
            {
                ++first;
            }
            auto last = first;
            while (last < count && spans[last].entry.distance - tolerance <= span.exit.distance)
            {
                ++last;
            }
            if (first < last)
            {
                if (spans[first].entry.distance < span.entry.distance)
                {
                    span.entry = spans[first].entry;
                }
                if (spans[last - 1].exit.distance > span.exit.distance)
                {
                    span.exit = spans[last - 1].exit;
                }
            }
            else if (count == Capacity)
            {
                // the farthest span gives way to a nearer one
                if (first == count)
                {
                    knownUntil = min(knownUntil, span.entry.distance);
                    return;
                }
                knownUntil = min(knownUntil, spans[count - 1].entry.distance);
                --count;
            }
            const auto removed = last - first;
            if (removed == 0)
            {
                for (auto index = count; index > first; --index)
                {
                    spans[index] = spans[index - 1];
                }
                ++count;
            }
            else
            {
                for (auto index = last; index < count; ++index)
                {
                    spans[index - removed + 1] = spans[index];
                }
                count -= removed - 1;
            }
            spans[first] = span;
        }
    };

    Lathe::Lathe(const std::vector<Float2>& profile, const Float smoothingAngle)
        : profileLength(Zero<Float>()), extent(Zero<Float>())
    {
        // the profile's points, radii at least 0, without repeated points
        std::vector<Float2> points;
        for (const auto& given : profile)
        {
            if (points.size() == MaxPoints)
            {
                break;
            }
            const auto point = Float2(max(x(given), Zero<Float>()), y(given));
            if (points.empty() || anyFalse(point == points.back()))
            {
                points.push_back(point);
            }
        }
        if (points.size() < 2)
        {
            return;
        }

        // the closed profile: from the axis to its first point, along it, to the axis and back along it
        std::vector<Float2> corners;
        if (x(points.front()) > Zero<Float>())
        {
            corners.emplace_back(Zero<Float>(), y(points.front()));
        }
        corners.insert(corners.end(), points.begin(), points.end());
        if (x(points.back()) > Zero<Float>())
        {
            corners.emplace_back(Zero<Float>(), y(points.back()));
        }
        std::vector<Edge> edges;
        auto doubleArea = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < corners.size(); ++index)
        {
            const auto& from = corners[index];
            const auto& to = corners[(index + 1) % corners.size()];
            doubleArea += x(from) * y(to) - x(to) * y(from);
            if (allTrue(from == to))
            {
                continue;
            }
            edges.push_back({from, to, NoSegment});
        }

        // the segments with a surface, their normals outwards: to the right of the way around where that is
        // counterclockwise (radius right, height up)
        const auto orientation = doubleArea < Zero<Float>() ? NegativeOne<Float>() : One<Float>();
        for (auto& edge : edges)
        {
            if (onAxis(edge.from, edge.to))
            {
                continue;
            }
            const auto along = edge.to - edge.from;
            const auto length = vectorization::length(along);
            const auto normal = Float2(y(along), -x(along)) * Float2(orientation / length);
            edge.segment = static_cast<UInt_32>(segments.size());
            segments.push_back({edge.from, edge.to, normal, normal, normal, profileLength, length});
            profileLength += length;
        }
        if (segments.empty())
        {
            return;
        }

        // the normals at the points, smoothed with the neighbouring segments (or the axis)
        const auto smoothingCosine = std::cos(smoothingAngle);
        for (auto index = Zero<ASizeT>(); index < edges.size(); ++index)
        {
            const auto& edge = edges[index];
            if (edge.segment == NoSegment)
            {
                continue;
            }
            auto& segment = segments[edge.segment];
            const auto& before = edges[(index + edges.size() - 1) % edges.size()];
            const auto& after = edges[(index + 1) % edges.size()];
            segment.fromNormal = before.segment == NoSegment
                ? axisNormal(segment.normal, smoothingCosine)
                : jointNormal(segment.normal, segments[before.segment].normal, smoothingCosine);
            segment.toNormal = after.segment == NoSegment
                ? axisNormal(segment.normal, smoothingCosine)
                : jointNormal(segment.normal, segments[after.segment].normal, smoothingCosine);
        }

        // the bands' heights: the corners' and where edges cross
        for (const auto& corner : corners)
        {
            heights.push_back(y(corner));
        }
        for (auto first = Zero<ASizeT>(); first < edges.size(); ++first)
        {
            for (auto second = first + 1; second < edges.size(); ++second)
            {
                if (auto height = Zero<Float>(); crossingHeight(edges[first], edges[second], height))
                {
                    heights.push_back(height);
                }
            }
        }
        std::ranges::sort(heights);
        heights.erase(std::ranges::unique(heights).begin(), heights.end());

        // each band's pieces: between the slanted edges that cross it, paired from the axis outwards
        std::vector<Piece> pieces;
        struct Crossing
        {
            Float radius;
            ASizeT edge;
        };
        std::vector<Crossing> crossings;
        for (auto band = Zero<ASizeT>(); band + 1 < heights.size(); ++band)
        {
            const auto middle = Half<Float>() * (heights[band] + heights[band + 1]);
            crossings.clear();
            for (auto index = Zero<ASizeT>(); index < edges.size(); ++index)
            {
                const auto& edge = edges[index];
                if (min(y(edge.from), y(edge.to)) < middle && middle < max(y(edge.from), y(edge.to)))
                {
                    crossings.push_back({radiusAt(edge, middle), index});
                }
            }
            std::ranges::sort(crossings, {}, &Crossing::radius);
            for (auto pair = Zero<ASizeT>(); pair + 1 < crossings.size(); pair += 2)
            {
                const auto& inner = crossings[pair];
                const auto& outer = crossings[pair + 1];
                if (outer.radius > inner.radius && edges[outer.edge].segment != NoSegment)
                {
                    pieces.push_back({band, band + 1, outer.edge, inner.edge});
                }
            }
        }

        // the pieces in blocks, their cones' radii along y as m + k y
        for (auto first = Zero<ASizeT>(); first < pieces.size(); first += Lanes)
        {
            alignas(YMM_ALIGNMENT) Float lowHeights[Lanes]{};
            alignas(YMM_ALIGNMENT) Float highHeights[Lanes]{};
            alignas(YMM_ALIGNMENT) Float outerOffsets[Lanes]{};
            alignas(YMM_ALIGNMENT) Float outerSlopes[Lanes]{};
            alignas(YMM_ALIGNMENT) Float innerOffsets[Lanes]{};
            alignas(YMM_ALIGNMENT) Float innerSlopes[Lanes]{};
            PieceBlock block{};
            for (auto lane = Zero<ASizeT>(); lane < min(Lanes, pieces.size() - first); ++lane)
            {
                const auto& piece = pieces[first + lane];
                const auto cone = [&](const Edge& edge, Float& offsetOut, Float& slopeOut) {
                    slopeOut = (x(edge.to) - x(edge.from)) / (y(edge.to) - y(edge.from));
                    offsetOut = x(edge.from) - slopeOut * y(edge.from);
                };
                const auto& outer = edges[piece.outer];
                const auto& inner = edges[piece.inner];
                lowHeights[lane] = heights[piece.low];
                highHeights[lane] = heights[piece.high];
                cone(outer, outerOffsets[lane], outerSlopes[lane]);
                block.outer[lane] = outer.segment;
                block.inner[lane] = inner.segment;
                if (inner.segment != NoSegment)
                {
                    cone(inner, innerOffsets[lane], innerSlopes[lane]);
                }
                block.low[lane] = piece.low;
                block.high[lane] = piece.high;
                block.lanes |= 1u << lane;
            }
            block.lowHeights = Float8(lowHeights);
            block.highHeights = Float8(highHeights);
            block.outerOffsets = Float8(outerOffsets);
            block.outerSlopes = Float8(outerSlopes);
            block.innerOffsets = Float8(innerOffsets);
            block.innerSlopes = Float8(innerSlopes);
            blocks.push_back(block);
        }

        auto radius = Zero<Float>();
        auto lowest = Infinity<Float>();
        auto highest = NegativeInfinity<Float>();
        for (const auto& corner : corners)
        {
            radius = max(radius, x(corner));
            lowest = min(lowest, y(corner));
            highest = max(highest, y(corner));
        }
        bounding = AxisAlignedBoundingBox(
            Float4(-radius, lowest, -radius, One<Float>()), Float4(radius, highest, radius, One<Float>())
        );
        extent = max(Two<Float>() * radius, highest - lowest);
    }

    Lathe::~Lathe() = default;

    const std::vector<Lathe::Segment>& Lathe::getSegments() const noexcept
    {
        return segments;
    }

    Float Lathe::getProfileLength() const noexcept
    {
        return profileLength;
    }

    AxisAlignedBoundingBox Lathe::getBounding() const noexcept
    {
        return bounding;
    }

    ASizeT Lathe::getFaceCount() const noexcept
    {
        return segments.size();
    }

    void Lathe::computeSpans(const RayCast& rayCast, Spans& spansOut) const noexcept
    {
        // from where the ray comes nearest to the center
        const auto& direction = rayCast.ray.direction;
        const auto shift = closestApproach(rayCast.ray);
        const auto origin = multiplyAdd(shift, direction, rayCast.ray.origin);
        const auto radialDirection = direction * Across;
        const Float8 a0(dot3(radialDirection, direction));
        const Float8 b0(dot3(radialDirection, origin));
        const Float8 c0(dot3(origin * Across, origin));
        const Float8 oy(y(origin));
        const auto upwards = y(direction) > Zero<Float>();
        const auto level = y(direction) == Zero<Float>();
        const Float8 dy(y(direction));
        const Float8 perDy(level ? Zero<Float>() : One<Float>() / y(direction));
        const Float8 shifts(x(shift));
        const auto tolerance = MergeTolerance * (vectorization::abs(x(shift)) + extent * rlength3(direction));

        alignas(YMM_ALIGNMENT) Float entries[Lanes];
        alignas(YMM_ALIGNMENT) Float exits[Lanes];
        alignas(YMM_ALIGNMENT) Float outerEntries[Lanes];
        alignas(YMM_ALIGNMENT) Float outerExits[Lanes];
        alignas(YMM_ALIGNMENT) Float innerEntries[Lanes];
        alignas(YMM_ALIGNMENT) Float innerExits[Lanes];
        for (const auto& block : blocks)
        {
            // inside the bands: between their planes (a level ray within their heights all along)
            Float8 slabEntries;
            Float8 slabExits;
            if (level)
            {
                const auto inside = (block.lowHeights <= oy) & (oy <= block.highHeights);
                slabEntries = select(inside, NegativeInfinity<Float8>(), Infinity<Float8>());
                slabExits = select(inside, Infinity<Float8>(), NegativeInfinity<Float8>());
            }
            else
            {
                const auto lows = multiplyAdd(block.lowHeights - oy, perDy, shifts);
                const auto highs = multiplyAdd(block.highHeights - oy, perDy, shifts);
                slabEntries = min(lows, highs);
                slabExits = max(lows, highs);
            }

            // and inside the outer cones
            Float8 outerIn;
            Float8 outerOut;
            coneSpans(block.outerOffsets, block.outerSlopes, oy, dy, a0, b0, c0, shifts, outerIn, outerOut);
            const auto blockEntries = max(slabEntries, outerIn);
            const auto blockExits = min(slabExits, outerOut);
            const auto hits = block.lanes & static_cast<unsigned>(isNegative(blockEntries < blockExits));
            if (hits == 0)
            {
                continue;
            }

            // without the inner cones
            Float8 innerIn;
            Float8 innerOut;
            coneSpans(block.innerOffsets, block.innerSlopes, oy, dy, a0, b0, c0, shifts, innerIn, innerOut);
            store(blockEntries, entries);
            store(blockExits, exits);
            store(outerIn, outerEntries);
            store(outerOut, outerExits);
            store(innerIn, innerEntries);
            store(innerOut, innerExits);
            for (auto remaining = hits; remaining != 0; remaining &= remaining - 1)
            {
                const auto lane = static_cast<ASizeT>(std::countr_zero(remaining));
                const Spans::Bound entry{
                    entries[lane], entries[lane] == outerEntries[lane]
                        ? coneSurface(block.outer[lane], false)
                        : planeSurface(upwards ? block.low[lane] : block.high[lane], !upwards)
                };
                const Spans::Bound exit{
                    exits[lane], exits[lane] == outerExits[lane]
                        ? coneSurface(block.outer[lane], false)
                        : planeSurface(upwards ? block.high[lane] : block.low[lane], upwards)
                };
                const auto innerEntry = innerEntries[lane];
                const auto innerExit = innerExits[lane];
                if (block.inner[lane] == NoSegment || !(innerEntry < innerExit))
                {
                    spansOut.add({entry, exit}, tolerance);
                    continue;
                }
                const auto innerSurface = coneSurface(block.inner[lane], true);
                if (const Spans::Bound before =
                        innerEntry < exit.distance ? Spans::Bound{innerEntry, innerSurface} : exit;
                    entry.distance < before.distance) {
                  spansOut.add({entry, before}, tolerance);
                }
                if (const Spans::Bound after =
                        innerExit > entry.distance ? Spans::Bound{innerExit, innerSurface} : entry;
                    after.distance < exit.distance) {
                  spansOut.add({after, exit}, tolerance);
                }
            }
        }
    }

    Float Lathe::startOf(const RayCast& rayCast, const Spans& spans) const noexcept
    {
        if (!selfOcclusion(rayCast, reinterpret_cast<ASizeT>(this)))
        {
            return Zero<Float>();
        }
        auto start = Zero<Float>();
        auto nearest = OwnTolerance * extent * rlength3(rayCast.ray.direction);
        for (auto index = Zero<ASizeT>(); index < spans.count; ++index)
        {
            for (const auto distance : {spans.spans[index].entry.distance, spans.spans[index].exit.distance})
            {
                if (vectorization::abs(distance) <= nearest)
                {
                    nearest = vectorization::abs(distance);
                    start = distance;
                }
            }
        }
        return start;
    }

    void Lathe::surfaceAt(
        const RayCast& rayCast, const Float distance, const UInt_32 surface, FacetIntersection& intersectionOut
    ) const noexcept
    {
        const auto msVertex = point(rayCast.ray, distance);
        const auto radial = msVertex * Across;
        const auto radius = length3(radial);
        const auto outwards = radial / Float4(max(radius, Epsilon<Float>()));

        // the segment there, how far along it, and the normal: away from the axis or towards it on a cone, down or up
        // on a plane (on the level segment there), the smoothed one turned with it where the profile crosses itself
        const Segment* segment = nullptr;
        auto share = Zero<Float>();
        auto normal = Float2();
        if ((surface & PlaneFlag) != 0)
        {
            const auto height = heights[(surface & ~PlaneFlag) >> 1];
            auto nearest = Infinity<Float>();
            for (const auto& candidate : segments)
            {
                if (y(candidate.from) != height || y(candidate.to) != height)
                {
                    continue;
                }
                const auto inner = min(x(candidate.from), x(candidate.to));
                const auto outer = max(x(candidate.from), x(candidate.to));
                if (const auto off = max(inner - radius, radius - outer); off < nearest)
                {
                    nearest = off;
                    segment = &candidate;
                }
            }
            normal = Float2(Zero<Float>(), (surface & 1u) != 0 ? One<Float>() : NegativeOne<Float>());
            if (segment)
            {
                share = (radius - x(segment->from)) / (x(segment->to) - x(segment->from));
            }
        }
        else
        {
            segment = &segments[surface >> 1];
            share = (y(msVertex) - y(segment->from)) / (y(segment->to) - y(segment->from));
            normal = (x(segment->normal) > Zero<Float>()) == ((surface & 1u) != 0) ? -segment->normal : segment->normal;
        }
        share = clamp(share, Zero<Float>(), One<Float>());

        auto smoothed = normal;
        auto along = Zero<Float>();
        if (segment)
        {
            smoothed = normalize(mix(segment->fromNormal, segment->toNormal, Float2(share)));
            if (dot(normal, segment->normal) < Zero<Float>())
            {
                smoothed = -smoothed;
            }
            along = (segment->start + share * segment->length) / profileLength;
        }
        const auto surfaceNormal =
            normalize3(multiplyAdd(outwards, Float4(x(normal)), OneY<Float4>() * Float4(y(normal))));
        const auto smoothedNormal =
            normalize3(multiplyAdd(outwards, Float4(x(smoothed)), OneY<Float4>() * Float4(y(smoothed))));

        intersectionOut.msVertex = msVertex;
        intersectionOut.msSurfaceNormal = surfaceNormal;
        intersectionOut.vertex = msVertex;
        intersectionOut.surfaceNormal = surfaceNormal;
        intersectionOut.smoothedNormal = smoothedNormal;
        intersectionOut.texCoords = blend<false, true, false, false>(cylinderSideCoordinates(msVertex), Float4(along));
        intersectionOut.node = this;
    }

    Float Lathe::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        Spans spans;
        computeSpans(rayCast, spans);
        const auto start = startOf(rayCast, spans);

        // the first bound ahead whose face isn't culled: an entry at the start or behind it is behind the ray
        const auto frontFacesCulled = frontfaceCulled(rayCast);
        const auto backFacesCulled = backfaceCulled(rayCast);
        for (auto index = Zero<ASizeT>(); index < spans.count; ++index)
        {
            const auto& [entry, exit] = spans.spans[index];
            if (exit.distance <= start)
            {
                continue;
            }
            const Spans::Bound* hit = nullptr;
            if (!frontFacesCulled && entry.distance > start && entry.distance >= Zero<Float>())
            {
                hit = &entry;
            }
            else if (!backFacesCulled && exit.distance > Zero<Float>())
            {
                hit = &exit;
            }
            else
            {
                continue;
            }
            if (outOfReach(rayCast, hit->distance))
            {
                break;
            }
            surfaceAt(rayCast, hit->distance, hit->surface, intersectionOut);
            return hit->distance;
        }
        return rayCast.maxDistance;
    }

    Float Lathe::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool Lathe::isSolid() const noexcept
    {
        return true;
    }

    void Lathe::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        Spans spans;
        computeSpans(rayCast, spans);
        const auto start = startOf(rayCast, spans);
        for (auto index = Zero<ASizeT>(); index < spans.count; ++index)
        {
            const auto& [entry, exit] = spans.spans[index];
            if (entry.distance >= spans.knownUntil || entry.distance >= rayCast.maxDistance)
            {
                break;
            }
            if (exit.distance <= start)
            {
                continue;
            }
            spansOut.add(
                entry.distance <= start ? NegativeInfinity<Float>() : entry.distance, entry.surface, exit.distance,
                exit.surface
            );
        }
        spansOut.knownUntil = min(spansOut.knownUntil, spans.knownUntil);
    }

    void Lathe::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(rayCast, bound.distance, bound.surface, intersectionOut);
    }

    Float Lathe::getIndividualIntersectionCosts() const noexcept
    {
        return MergeCosts + BlockCosts * static_cast<Float>(blocks.size());
    }
}
