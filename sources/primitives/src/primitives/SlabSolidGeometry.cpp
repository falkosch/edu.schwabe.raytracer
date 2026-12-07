#include "primitives/SlabSolidGeometry.h"
#include "../stdafx.h"

#include "primitives/ConvexCrossing.h"

namespace primitives
{
    SlabSolidGeometry::SlabSolidGeometry() noexcept
        : laneNormals(Zero<Float4>(), Zero<Float4>(), Zero<Float4>(), Zero<Float4>()), lowest(-FarAway),
          highest(FarAway)
    {
    }

    SlabSolidGeometry::SlabSolidGeometry(
        const MFloat4x4& normals, const Float4& lowestIn, const Float4& highestIn
    ) noexcept
        : laneNormals(transpose(normals)), lowest(lowestIn), highest(highestIn)
    {
    }

    namespace
    {
        // The span of the ray's line in the solid, and per slab where the ray enters and leaves it and how it runs
        // along the slab's normal, which tell the faces (slabFace): onSpan(span, entries, exits, facings), onMiss()
        // where it misses
        template <typename OnMiss, typename OnSpan>
        auto slabSpan(
            const Ray& ray, const SlabSolidGeometry& solid, const OnMiss& onMiss, const OnSpan& onSpan
        ) noexcept
        {
            // along each slab's normal: how the ray runs, where it starts, where it meets the slab's two planes
            const auto& direction = ray.direction;
            const auto& origin = ray.origin;
            const auto& normals = solid.laneNormals;
            const auto facings = multiplyAdd(
                normals.row0, xxxx(direction),
                multiplyAdd(normals.row1, yyyy(direction), normals.row2 * zzzz(direction))
            );
            const auto heights = multiplyAdd(
                normals.row0, xxxx(origin), multiplyAdd(normals.row1, yyyy(origin), normals.row2 * zzzz(origin))
            );
            const auto perFacing = clamp(
                One<Float4>() / facings, Float4(-SlabSolidGeometry::FarAway), Float4(SlabSolidGeometry::FarAway)
            );
            const auto toLowest = (solid.lowest - heights) * perFacing;
            const auto toHighest = (solid.highest - heights) * perFacing;
            const auto entries = min(toLowest, toHighest);
            const auto exits = max(toLowest, toHighest);
            const auto entry = max(entries);
            const auto exit = min(exits);
            if (entry > exit || exit < Zero<Float>())
            {
                return onMiss();
            }
            return onSpan(Float4(entry, exit), entries, exits, facings);
        }

        // The face where the ray enters (or leaves) the solid: it enters through the face that the slab's normal points
        // out of where it runs against the normal
        [[nodiscard]] ASizeT slabFace(
            const Float4& entries, const Float4& exits, const Float4& facings, const bool enters
        ) noexcept
        {
            const auto slab = enters ? argmax(entries) : argmin(exits);
            const auto against = static_cast<ASizeT>(isNegative(facings) >> slab & 1);
            return 2 * slab + (enters ? One<ASizeT>() - against : against);
        }
    }

    SlabSolidGeometry::Hit nearestIntersection(
        const RayCast& rayCast, const SlabSolidGeometry& solid, const Size2::ValueType originId
    ) noexcept
    {
        return slabSpan(
            rayCast.ray, solid, [&] { return SlabSolidGeometry::Hit{rayCast.maxDistance, Zero<ASizeT>()}; },
            [&](const Float4& span, const Float4& entries, const Float4& exits, const Float4& facings)
            {
                const auto [distance, side] = seenCrossing(rayCast, span, originId);
                return SlabSolidGeometry::Hit{
                    distance, slabFace(entries, exits, facings, side == ConvexCrossing::Entry)
                };
            }
        );
    }

    SlabSolidGeometry::Span crossings(const Ray& ray, const SlabSolidGeometry& solid) noexcept
    {
        return slabSpan(
            ray, solid,
            []
            {
                return SlabSolidGeometry::Span{
                    Float4(One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()), Zero<ASizeT>(), Zero<ASizeT>()
                };
            },
            [](const Float4& span, const Float4& entries, const Float4& exits, const Float4& facings)
            {
                return SlabSolidGeometry::Span{
                    span, slabFace(entries, exits, facings, true), slabFace(entries, exits, facings, false)
                };
            }
        );
    }
}
