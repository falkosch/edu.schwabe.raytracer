#include "raytracing/geometry/forms/Lathe.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/cylinder_coordinates.h"

#include <cmath>

namespace raytracer
{
    namespace
    {
        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};

        // The costs of the spans' merge and of each block of pieces (intersection_benchmarks.cpp: a lathe of one block
        // takes 150 to 185 cycles with its hit record, of four 255 to 295, a sphere 85 to 88 where its own test takes
        // 18)
        constexpr auto MergeCosts = static_cast<Float>(60);
        constexpr auto BlockCosts = static_cast<Float>(37);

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
    }

    Lathe::Lathe(const std::vector<Float2>& profile, const Float smoothingAngle)
        : geometry(profile), profileLength(Zero<Float>())
    {
        // twice the area the closed profile runs around, by its edges
        const auto& edges = geometry.edges;
        auto doubleArea = Zero<Float>();
        for (const auto& edge : edges)
        {
            doubleArea += x(edge.from) * y(edge.to) - x(edge.to) * y(edge.from);
        }

        // the segments with a surface, their normals outwards: to the right of the way around where that is
        // counterclockwise (radius right, height up)
        const auto orientation = doubleArea < Zero<Float>() ? NegativeOne<Float>() : One<Float>();
        for (const auto& edge : edges)
        {
            if (edge.segment == LatheGeometry::NoSegment)
            {
                continue;
            }
            const auto along = edge.to - edge.from;
            const auto length = vectorization::length(along);
            const auto normal = Float2(y(along), -x(along)) * Float2(orientation / length);
            segments.push_back({edge.from, edge.to, normal, normal, normal, profileLength, length});
            profileLength += length;
        }

        // the normals at the points, smoothed with the neighbouring segments (or the axis)
        const auto smoothingCosine = std::cos(smoothingAngle);
        for (auto index = Zero<ASizeT>(); index < edges.size(); ++index)
        {
            const auto& edge = edges[index];
            if (edge.segment == LatheGeometry::NoSegment)
            {
                continue;
            }
            auto& segment = segments[edge.segment];
            const auto& before = edges[(index + edges.size() - 1) % edges.size()];
            const auto& after = edges[(index + 1) % edges.size()];
            segment.fromNormal = before.segment == LatheGeometry::NoSegment
                ? axisNormal(segment.normal, smoothingCosine)
                : jointNormal(segment.normal, segments[before.segment].normal, smoothingCosine);
            segment.toNormal = after.segment == LatheGeometry::NoSegment
                ? axisNormal(segment.normal, smoothingCosine)
                : jointNormal(segment.normal, segments[after.segment].normal, smoothingCosine);
        }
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
        return bounding(geometry);
    }

    ASizeT Lathe::getFaceCount() const noexcept
    {
        return segments.size();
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
        if ((surface & LatheGeometry::PlaneFlag) != 0)
        {
            const auto height = geometry.heights[(surface & ~LatheGeometry::PlaneFlag) >> 1];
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
        const auto hit = nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this));
        if (outOfReach(rayCast, hit.distance))
        {
            return rayCast.maxDistance;
        }
        surfaceAt(rayCast, hit.distance, hit.surface, intersectionOut);
        return hit.distance;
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
        LatheGeometry::Spans spans;
        crossings(rayCast.ray, geometry, spans);
        const auto start = startOf(rayCast, geometry, spans, reinterpret_cast<ASizeT>(this));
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
        return MergeCosts + BlockCosts * static_cast<Float>(geometry.blocks.size());
    }

    Lathe::ProfilePlace Lathe::placeOf(const FacetIntersection& hit) const noexcept
    {
        const auto radial = hit.msVertex * Across;
        const auto radius = length3(radial);
        const auto outwards = radial / Float4(max(radius, Epsilon<Float>()));
        const auto place = Float2(radius, y(hit.msVertex));
        const auto normal = Float2(dot3(hit.msSurfaceNormal, outwards), y(hit.msSurfaceNormal));

        // (the hit's record doesn't name the segment: up to MaxPoints of them, once per hit)
        constexpr auto SameNormal = static_cast<Float>(0.999);
        const Segment* segment = nullptr;
        auto share = Zero<Float>();
        auto nearest = Infinity<Float>();
        for (const auto& candidate : segments)
        {
            if (vectorization::abs(dot(candidate.normal, normal)) < SameNormal)
            {
                continue;
            }
            const auto way = candidate.to - candidate.from;
            const auto along = clamp(
                dot(place - candidate.from, way) / (candidate.length * candidate.length), Zero<Float>(), One<Float>()
            );
            const auto off = place - candidate.from - way * Float2(along);
            if (const auto distance = dot(off, off); distance < nearest)
            {
                nearest = distance;
                segment = &candidate;
                share = along;
            }
        }
        return {outwards, place, segment, share, segment && dot(normal, segment->normal) < Zero<Float>()};
    }

    bool Lathe::smoothPointAt(const FacetIntersection& hit, SmoothPoint& pointOut) const noexcept
    {
        const auto [outwards, place, segment, share, reversed] = placeOf(hit);
        // (a segment without smoothing keeps its own normal at both ends)
        if (!segment
            || (allTrue(segment->fromNormal == segment->normal) && allTrue(segment->toNormal == segment->normal)))
        {
            return false;
        }
        // as Mesh::smoothPointAt has it, with the segment's two ends for a facet's corners: around the axis the
        // surface is round
        const auto side = Float2(reversed ? NegativeOne<Float>() : One<Float>());
        const auto fromNormal = segment->fromNormal * side;
        const auto toNormal = segment->toNormal * side;
        const auto fromDepth = max(-dot(place - segment->from, fromNormal), Zero<Float>()) * (One<Float>() - share);
        const auto toDepth = max(-dot(place - segment->to, toNormal), Zero<Float>()) * share;
        if (!(fromDepth + toDepth > Zero<Float>()))
        {
            return false;
        }
        const auto inSpace = [&outwards](const Float2& inProfile)
        {
            return multiplyAdd(outwards, Float4(x(inProfile)), OneY<Float4>() * Float4(y(inProfile)));
        };
        pointOut.msVertex = hit.msVertex
            + Half<Float4>() * inSpace(fromNormal * Float2(fromDepth) + toNormal * Float2(toDepth));
        pointOut.normal = normalize3(inSpace(mix(fromNormal, toNormal, Float2(share))));
        return true;
    }

    SurfaceDifferentials Lathe::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        const auto [outwards, place, segment, share, reversed] = placeOf(hit);
        if (!segment)
        {
            return {};
        }
        const auto radius = x(place);

        // v along the segment, by the profile's whole length; the normal turns around the axis and along the segment
        // by its smoothed normals, both the other way where the surface is seen as its other side
        const auto direction = (segment->to - segment->from) / Float2(segment->length);
        const auto smoothed = normalize(mix(segment->fromNormal, segment->toNormal, Float2(share)));
        const auto aroundAxis = x(smoothed) / max(radius, Epsilon<Float>());
        const auto alongProfile = dot(segment->toNormal - segment->fromNormal, direction) / segment->length;
        const auto curvature = Half<Float>() * (aroundAxis + alongProfile);
        const auto perProfile = Float4(One<Float>() / profileLength);
        return {
            aroundAxisGradient(hit.msVertex),
            multiplyAdd(outwards, Float4(x(direction)), OneY<Float4>() * Float4(y(direction))) * perProfile,
            reversed ? -curvature : curvature
        };
    }
}
