#include "raytracing/geometry/forms/RoundBox.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/ConvexCrossing.h"
#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "raytracing/geometry/forms/closest_approach.h"
#include "raytracing/geometry/forms/convex_span.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        const Float4 SignBit{NegativeZero<Float4>()};

        // Added to a divisor, it changes none but 0
        const Float4 Nudge{static_cast<Float>(1e-12)};

        // A ray along a slab's planes crosses them this far away per unit between them
        const Float4 FarAway{static_cast<Float>(1e12)};

        // The least rounding: the normals follow from the way from the core to the surface, whose digits it keeps
        constexpr auto MinRadius = static_cast<Float>(1e-3);

        // Negates the entry (lane x)
        const Float4 EntryLaneSignBit{NegativeZero<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()};
        const Float8 LaneSignBits{NegativeZero<Float8>()};
        const Float8 LaneInfinities{Infinity<Float8>()};
        const Float8 LaneNegativeInfinities{NegativeInfinity<Float8>()};

        // The offset of a coordinate from the core's nearest point, one lane per point on the ray
        template <typename Lanes>
        [[nodiscard]] Lanes
        offsetFromCore(const Lanes& coordinate, const Lanes& halfExtent, const Lanes& signBits) noexcept
        {
            return coordinate - min(max(coordinate, halfExtent ^ signBits), halfExtent);
        }
    }

    RoundBox::RoundBox() noexcept : RoundBox(One<Float3>(), static_cast<Float>(0.2))
    {
    }

    RoundBox::RoundBox(const Float3& halfExtentsIn, const Float radiusIn) noexcept
        : halfExtents(convert<Float4>(halfExtentsIn)),
          radius(min(max(radiusIn, MinRadius), min(halfExtentsIn))),
          core(max(halfExtents - Float4(radius), Zero<Float4>())), coreLanes(convert<Float3>(core))
    {
        assert(radiusIn >= Zero<Float>() && min(halfExtentsIn) >= radiusIn);
        core = zeroW(core);
    }

    RoundBox::~RoundBox() = default;

    AxisAlignedBoundingBox RoundBox::getBounding() const noexcept
    {
        return AxisAlignedBoundingBox(oneW(-halfExtents), oneW(halfExtents));
    }

    namespace
    {
        // Where a span function finds none: x > y
        const Float4 Miss{One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()};

        // The span of the ray's line in the solid: where it enters it (x) and leaves it (y), x > y where it misses
        [[nodiscard]] Float4 roundBoxSpan(const RayCast& rayCast, const RoundBox& box) noexcept
        {
            const auto& direction = rayCast.ray.direction;
            const auto shift = closestApproach(rayCast.ray);
            const auto origin = multiplyAdd(shift, direction, rayCast.ray.origin);

            // the ray's span in the box around it, that of its three slabs
            const auto perDirection = clamp(rayCast.ray.reciprocalDirection, FarAway ^ SignBit, FarAway);
            const auto reach = abs(perDirection);
            const auto middles = origin * perDirection ^ SignBit;
            const auto outer = reach * box.halfExtents;
            const auto outerEntry = max3v(middles - outer);
            const auto outerExit = min3v(middles + outer);
            if (!(x(outerEntry) <= x(outerExit)))
            {
                return Miss;
            }

            // on the flat parts of two faces (a point there is beyond the core along their axis only), the box's own
            // span
            const auto outerSpan = blend<false, true, false, false>(outerEntry, outerExit);
            const auto beyondAtEntry = isNegative(abs(multiplyAdd(direction, outerEntry, origin)) > box.core) & 7;
            const auto beyondAtExit = isNegative(abs(multiplyAdd(direction, outerExit, origin)) > box.core) & 7;
            if (((beyondAtEntry & (beyondAtEntry - 1)) | (beyondAtExit & (beyondAtExit - 1))) == 0)
            {
                return outerSpan + shift;
            }

            // Where it crosses the planes of the core's faces, between which its squared distance from the core is a
            // quadratic, and where that begins and ends (lanes 3 and 7)
            const auto inner = reach * box.core;
            const auto breaks = clamp(
                Float8(
                    blend<false, false, false, true>(middles - inner, outerEntry),
                    blend<false, false, false, true>(middles + inner, outerExit)
                ),
                Float8(outerEntry), Float8(outerExit)
            );
            // the offset from the core's nearest point there, its squared length and how that changes along the ray
            const Float3x8 directions(convert<Float3>(direction));
            const auto points = multiplyAdd(directions, breaks, Float3x8(convert<Float3>(origin)));
            const Float3x8 offsets(
                offsetFromCore(points.soaX, box.coreLanes.soaX, LaneSignBits),
                offsetFromCore(points.soaY, box.coreLanes.soaY, LaneSignBits),
                offsetFromCore(points.soaZ, box.coreLanes.soaZ, LaneSignBits)
            );
            const auto squaredRadius = box.radius * box.radius;
            const auto outside = dot(offsets, offsets) > Float8(squaredRadius);
            const auto approaching = dot(offsets, directions) < Zero<Float8>();
            const auto before = outside & approaching;
            const auto after = andnot(approaching, outside);

            // The pieces in which it enters the solid (lane x) and leaves it (y), between the last break before it and
            // the next one, the last one not after it and the next one. There is none where it enters or leaves the box
            // on the flat part of a face, whose solid begins there.
            const Float4 begins(
                max(blendMasked(LaneNegativeInfinities, breaks, before)),
                max(blendMasked(breaks, LaneNegativeInfinities, after))
            );
            const Float4 ends(
                min(blendMasked(breaks, LaneInfinities, before)), min(blendMasked(LaneInfinities, breaks, after))
            );
            const auto onFlat = blend<false, true, false, false>(begins, ends ^ SignBit) == NegativeInfinity<Float4>();

            // the quadratics there, around the pieces' middles: of the offsets along the axes whose slab it is outside
            // of
            const auto around = Half<Float4>() * (begins + ends);
            const auto offsetX =
                offsetFromCore(multiplyAdd(xxxx(direction), around, xxxx(origin)), xxxx(box.core), SignBit);
            const auto offsetY =
                offsetFromCore(multiplyAdd(yyyy(direction), around, yyyy(origin)), yyyy(box.core), SignBit);
            const auto offsetZ =
                offsetFromCore(multiplyAdd(zzzz(direction), around, zzzz(origin)), zzzz(box.core), SignBit);
            const auto alongX = blendMasked(xxxx(direction), Zero<Float4>(), offsetX == Zero<Float4>());
            const auto alongY = blendMasked(yyyy(direction), Zero<Float4>(), offsetY == Zero<Float4>());
            const auto alongZ = blendMasked(zzzz(direction), Zero<Float4>(), offsetZ == Zero<Float4>());
            const auto a = multiplyAdd(alongX, alongX, multiplyAdd(alongY, alongY, multiplyAdd(alongZ, alongZ, Nudge)));
            const auto b = multiplyAdd(alongX, offsetX, multiplyAdd(alongY, offsetY, alongZ * offsetZ));
            const auto c = multiplyAdd(
                offsetX, offsetX, multiplyAdd(offsetY, offsetY, multiplySub(offsetZ, offsetZ, Float4(squaredRadius)))
            );
            const auto discriminants = multiplySub(b, b, a * c);
            // a ray that comes near the core without getting within the radius: its piece has no roots; one that leaves
            // the box before that has no break after the last one before
            const auto missed = andnot(onFlat, discriminants < Zero<Float4>())
                | blend<false, true, false, false>(ends == Infinity<Float4>(), begins == NegativeInfinity<Float4>());
            if ((isNegative(missed) & 3) != 0)
            {
                return Miss;
            }
            const auto roots = sqrt(discriminants) ^ EntryLaneSignBit;
            const auto crossings = around + (roots - b) / a;
            return shift + blendMasked(crossings, outerSpan, onFlat);
        }
    }

    Float roundBoxIntersection(const RayCast& rayCast, const RoundBox& box, const Size2::ValueType originId) noexcept
    {
        return seenCrossing(rayCast, roundBoxSpan(rayCast, box), originId).distance;
    }

    Float4 RoundBox::normalAt(const Float4& point) const noexcept
    {
        const auto position = zeroW(point);
        return normalize3(position - clamp(position, -core, core));
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const RoundBox& box, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = box.normalAt(msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            intersectionOut.texCoords = boxFaceCoordinates(msVertex, box.getBounding(), boxFaceOf(normal));
            intersectionOut.node = &box;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const RoundBox& box, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, box, intersectionOut);
            return d;
        }
    }

    Float RoundBox::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            roundBoxIntersection(rayCast, *this, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float RoundBox::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool RoundBox::isSolid() const noexcept
    {
        return true;
    }

    void RoundBox::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        addConvexSpan(
            rayCast, roundBoxSpan(rayCast, *this), reinterpret_cast<ASizeT>(this), Zero<UInt_32>(), Zero<UInt_32>(),
            spansOut
        );
    }

    void RoundBox::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }
}
