#include "raytracing/shading/FacetEmitter.h"
#include "../../stdafx.h"

#include "raytracing/geometry/forms/Box.h"
#include "raytracing/geometry/forms/SlabSolid.h"
#include "raytracing/geometry/forms/TruncatedPyramid.h"
#include "raytracing/geometry/forms/goursat_facets.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"

#include <algorithm>
#include <bit>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;

        // the smallest length and area divided by
        constexpr auto Tiny = static_cast<Float>(1e-20);

        // A facet whose edges are shorter than this share of its distance lights by the far field (its area at its
        // center): an error below 1e-4, where Lambert's formula would lose more to rounding
        constexpr auto FarFieldReach = static_cast<Float>(1e-2);

        // The facets of a Goursat surface's octants that stand for it, and those that measure it
        constexpr ASizeT GoursatAround = 12;
        constexpr ASizeT GoursatRings = 2;
        constexpr ASizeT GoursatFineAround = 48;
        constexpr ASizeT GoursatFineRings = 8;

        // The area of the facets placed by the matrix
        [[nodiscard]] Float placedArea(const std::vector<primitives::Facet>& facets, const MFloat4x4& model) noexcept
        {
            auto doubleArea = Zero<Float>();
            for (const auto& facet : facets)
            {
                doubleArea += length3(cross3(model * zeroW(facet.v1 - facet.v0), model * zeroW(facet.v2 - facet.v0)));
            }
            return Half<Float>() * doubleArea;
        }

        // How far the middles of the facets placed by the matrix are from the surface at most: along the normal by the
        // slope of the surface's function there (first order)
        [[nodiscard]] Float placedDepth(
            const std::vector<primitives::Facet>& facets, const Goursat& goursat, const MFloat4x4& model
        ) noexcept
        {
            auto depth = Zero<Float>();
            for (const auto& facet : facets)
            {
                const auto middle = (facet.v0 + facet.v1 + facet.v2) / Float4(static_cast<Float>(3));
                const auto beyond = multiplySub(middle, middle, Float4(goursat.hollowness));
                const auto value = dot3(beyond, beyond) - goursat.squaredRadius;
                const auto slope = static_cast<Float>(4) * length3(middle * beyond);
                const auto offset = goursat.normalAt(middle) * Float4(value / max(slope, Tiny));
                depth = max(depth, length3(model * zeroW(offset)));
            }
            return depth;
        }

        // The angle between the directions to an edge's ends times the cosine between the normal and the plane through
        // them, from one end and the edge to the other: twice the edge's part of Lambert's formula
        Float8 edgeLight(const Float3x8& corner, const Float3x8& edge, const Float3& normal) noexcept
        {
            const auto edgeNormals = cross(corner, edge);
            const auto sines = length(edgeNormals);
            const auto angles = atan2(dot(corner, corner + edge), sines);
            return select(
                sines > Zero<Float8>(), angles * dot(edgeNormals, normal) / max(sines, Float8(Tiny)), Zero<Float8>()
            );
        }

        // The light per radiance of a triangle that faces the point and that its horizon cuts: the part above it, a
        // triangle or a quadrilateral, whose corners are relative to the point
        [[nodiscard]] Float clippedLight(const Float4 (&corners)[3], const Float4& normal) noexcept
        {
            Float4 above[4];
            auto count = Zero<ASizeT>();
            for (auto index = Zero<ASizeT>(); index < 3; ++index)
            {
                const auto& corner = corners[index];
                const auto& next = corners[(index + One<ASizeT>()) % 3];
                const auto height = dot3(corner, normal);
                const auto nextHeight = dot3(next, normal);
                if (height > Zero<Float>())
                {
                    above[count++] = corner;
                }
                if ((height > Zero<Float>()) != (nextHeight > Zero<Float>()))
                {
                    above[count++] = mix(corner, next, height / (height - nextHeight));
                }
            }
            if (count < 3)
            {
                return Zero<Float>();
            }
            // its edges one per lane
            Float3 starts[Lanes]{};
            Float3 edges[Lanes]{};
            for (auto index = Zero<ASizeT>(); index < count; ++index)
            {
                starts[index] = convert<Float3>(above[index]);
                edges[index] = convert<Float3>(above[(index + One<ASizeT>()) % count] - above[index]);
            }
            return Half<Float>()
                * vectorization::abs(
                    horizontalSum(edgeLight(Float3x8(starts), Float3x8(edges), convert<Float3>(normal)))
                );
        }

        // The triangles of the solids' faces as corner indices, counterclockwise seen from outside. A corner's bits are
        // the sides of x, y and z it lies on.
        constexpr ASizeT BoxFaces[6][4] = {
            {1, 3, 7, 5}, {0, 4, 6, 2}, {2, 6, 7, 3}, {0, 1, 5, 4}, {4, 5, 7, 6}, {0, 2, 3, 1}
        };

        // The facets of the solid between two rectangles in the planes y = -1 and y = 1 of these half sizes (x, z)
        [[nodiscard]] std::vector<Facet> solidFacets(const Float2& bottom, const Float2& top)
        {
            Float4 corners[8];
            for (auto corner = Zero<ASizeT>(); corner < 8; ++corner)
            {
                const auto side = [corner](const ASizeT axis)
                {
                    return (corner >> axis) & One<ASizeT>() ? One<Float>() : NegativeOne<Float>();
                };
                const auto& half = side(1) > Zero<Float>() ? top : bottom;
                corners[corner] = Float4(side(0) * x(half), side(1), side(2) * y(half), One<Float>());
            }
            std::vector<Facet> facets;
            for (const auto& face : BoxFaces)
            {
                facets.emplace_back(corners[face[0]], corners[face[1]], corners[face[2]]);
                facets.emplace_back(corners[face[2]], corners[face[3]], corners[face[0]]);
            }
            return facets;
        }
    }

    std::optional<FacetEmitter> FacetEmitter::of(const Form& form, const MFloat4x4& model)
    {
        std::vector<primitives::Facet> formFacets;
        if (dynamic_cast<const Box*>(&form))
        {
            formFacets = solidFacets(One<Float2>(), One<Float2>());
        }
        else if (const auto* const pyramid = dynamic_cast<const TruncatedPyramid*>(&form))
        {
            formFacets = solidFacets(pyramid->bottomHalfSize, pyramid->topHalfSize);
        }
        else if (const auto* const solid = dynamic_cast<const SlabSolid*>(&form))
        {
            for (const auto& face : solid->faces)
            {
                for (auto corner = 2 * One<ASizeT>(); corner < face.corners.size(); ++corner)
                {
                    formFacets.emplace_back(face.corners[0], face.corners[corner - 1], face.corners[corner]);
                }
            }
        }
        else if (const auto* const mesh = dynamic_cast<const Mesh*>(&form))
        {
            if (mesh->getFaceCount() > MaxFacets)
            {
                return std::nullopt;
            }
            formFacets = mesh->getFacets();
        }

        FacetEmitter emitter;
        if (const auto* const goursat = dynamic_cast<const Goursat*>(&form))
        {
            formFacets = goursatFacets(*goursat, GoursatAround, GoursatRings);
            emitter.areaScale =
                placedArea(goursatFacets(*goursat, GoursatFineAround, GoursatFineRings), model)
                / placedArea(formFacets, model);
            emitter.depth = Two<Float>() * placedDepth(formFacets, *goursat, model);
        }
        for (const auto& formFacet : formFacets)
        {
            Facet facet{};
            facet.corner = zeroW(model * formFacet.v0);
            facet.firstEdge = zeroW(model * zeroW(formFacet.v1 - formFacet.v0));
            facet.secondEdge = zeroW(model * zeroW(formFacet.v2 - formFacet.v0));
            const auto normal = cross3(facet.firstEdge, facet.secondEdge);
            const auto doubleArea = length3(normal);
            // a side of no size has facets without area
            if (doubleArea > Tiny)
            {
                facet.normal = normal / doubleArea;
                facet.area = Half<Float>() * doubleArea;
                emitter.facets.push_back(facet);
            }
        }
        if (emitter.facets.empty())
        {
            return std::nullopt;
        }

        for (auto first = Zero<ASizeT>(); first < emitter.facets.size(); first += Lanes)
        {
            Float3 corners[Lanes]{};
            Float3 firstEdges[Lanes]{};
            Float3 secondEdges[Lanes]{};
            Float3 normals[Lanes]{};
            alignas(YMM_ALIGNMENT) Float areas[Lanes]{};
            for (auto lane = Zero<ASizeT>(); lane < min(Lanes, emitter.facets.size() - first); ++lane)
            {
                const auto& facet = emitter.facets[first + lane];
                corners[lane] = convert<Float3>(facet.corner);
                firstEdges[lane] = convert<Float3>(facet.firstEdge);
                secondEdges[lane] = convert<Float3>(facet.secondEdge);
                normals[lane] = convert<Float3>(facet.normal);
                areas[lane] = facet.area;
            }
            emitter.blocks.push_back({
                Float3x8(corners), Float3x8(firstEdges), Float3x8(secondEdges), Float3x8(normals), Float8(areas)
            });
        }
        return emitter;
    }

    Float FacetEmitter::area() const noexcept
    {
        auto areas = Zero<Float8>();
        for (const auto& block : blocks)
        {
            areas += block.areas;
        }
        return areaScale * horizontalSum(areas);
    }

    FacetEmitter::View FacetEmitter::viewFrom(const Float4& point, const Float4& normal) const noexcept
    {
        View view;
        const auto point3 = Float3x8(convert<Float3>(point));
        const auto normal3 = convert<Float3>(normal);
        alignas(YMM_ALIGNMENT) Float light[Lanes];
        auto whole = Zero<Float>();
        for (auto blockIndex = Zero<ASizeT>(); blockIndex < blocks.size(); ++blockIndex)
        {
            const auto& block = blocks[blockIndex];
            const auto corners = block.corners - point3;
            const auto seconds = corners + block.firstEdges;
            const auto thirds = corners + block.secondEdges;
            // the facets that face the point, and the heights of their corners over its horizon
            const auto distances = -dot(corners, block.normals);
            const auto facing = (distances > Zero<Float8>()) & (block.areas > Zero<Float8>());
            const auto height = dot(corners, normal3);
            const auto secondHeight = dot(seconds, normal3);
            const auto thirdHeight = dot(thirds, normal3);
            const auto lowest = min(height, min(secondHeight, thirdHeight));
            const auto highest = max(height, max(secondHeight, thirdHeight));
            const auto lit = facing & (highest > Zero<Float8>());
            store(Zero<Float8>(), light);
            if (anyTrue(lit))
            {
                const auto nearLight = Half<Float8>()
                    * abs(
                        edgeLight(corners, block.firstEdges, normal3)
                        + edgeLight(seconds, block.secondEdges - block.firstEdges, normal3)
                        + edgeLight(thirds, -block.secondEdges, normal3)
                    );
                const auto center = multiplyAdd(
                    block.firstEdges + block.secondEdges, Float8(One<Float>() / static_cast<Float>(3)), corners
                );
                const auto distanceSquared = dot(center, center);
                const auto farLight =
                    block.areas * distances * dot(center, normal3) / (distanceSquared * distanceSquared);
                const auto edgeSquared =
                    max(dot(block.firstEdges, block.firstEdges), dot(block.secondEdges, block.secondEdges));
                const auto isFar = edgeSquared < Float8(sqr(FarFieldReach)) * distanceSquared;
                const auto aboveHorizon = lit & (lowest >= Zero<Float8>());
                store(select(aboveHorizon, select(isFar, farLight, nearLight), Zero<Float8>()), light);
                // those the horizon cuts, one by one
                alignas(YMM_ALIGNMENT) Float cut[Lanes];
                store(select(lit & (lowest < Zero<Float8>()), One<Float8>(), Zero<Float8>()), cut);
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    if (cut[lane] > Zero<Float>())
                    {
                        const auto& facet = facets[blockIndex * Lanes + lane];
                        const auto corner = facet.corner - zeroW(point);
                        light[lane] =
                            clippedLight({corner, corner + facet.firstEdge, corner + facet.secondEdge}, normal);
                    }
                }
            }
            for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
            {
                view.starts[blockIndex * Lanes + lane] = whole;
                whole += light[lane];
            }
        }
        view.starts[blocks.size() * Lanes] = whole;
        view.projectedSolidAngle = areaScale * whole;
        return view;
    }

    FacetEmitter::Samples FacetEmitter::sample(
        const View& view, const Float4& point, const Float8& xiX, const Float8& xiY
    ) const noexcept
    {
        alignas(YMM_ALIGNMENT) Float places[Lanes];
        const auto whole = view.starts[blocks.size() * Lanes];
        store(xiX * Float8(whole), places);
        Float3 corners[Lanes];
        Float3 firstEdges[Lanes];
        Float3 secondEdges[Lanes];
        Float3 normals[Lanes];
        alignas(YMM_ALIGNMENT) Float within[Lanes];
        alignas(YMM_ALIGNMENT) Float areasPerShare[Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            // the last facet that begins at or before the place, one of those that light
            const auto* const starts = view.starts;
            const auto* const end = starts + facets.size() + One<ASizeT>();
            auto index = static_cast<ASizeT>(std::upper_bound(starts, end, places[lane]) - starts);
            index = min(index, facets.size()) - min(index, One<ASizeT>());
            while (index > Zero<ASizeT>() && !(starts[index + One<ASizeT>()] > starts[index]))
            {
                --index;
            }
            const auto light = starts[index + One<ASizeT>()] - starts[index];
            const auto& facet = facets[index];
            corners[lane] = convert<Float3>(facet.corner - zeroW(point));
            firstEdges[lane] = convert<Float3>(facet.firstEdge);
            secondEdges[lane] = convert<Float3>(facet.secondEdge);
            normals[lane] = convert<Float3>(facet.normal);
            within[lane] = light > Zero<Float>() ? (places[lane] - starts[index]) / light : Zero<Float>();
            areasPerShare[lane] = light > Zero<Float>() ? facet.area * view.projectedSolidAngle / light : Zero<Float>();
        }
        // equal areas of a triangle by the square root of one variable
        const auto roots = sqrt(clamp(Float8(within), Zero<Float8>(), One<Float8>()));
        const auto alongSecond = roots * xiY;
        const auto toPoints = multiplyAdd(
            Float3x8(secondEdges), alongSecond,
            multiplyAdd(Float3x8(firstEdges), roots - alongSecond, Float3x8(corners))
        );
        const auto distancesSquared = dot(toPoints, toPoints);
        const auto facing = max(-dot(toPoints, Float3x8(normals)), Zero<Float8>());
        return {
            toPoints,
            Float8(areasPerShare) * facing / max(distancesSquared * sqrt(distancesSquared), Float8(Tiny))
        };
    }

    Float FacetEmitter::density(
        const View& view, const Float4& point, const Float4& toPoint, const Float tolerance
    ) const noexcept
    {
        const auto point3 = Float3x8(convert<Float3>(point));
        const auto direction = Float3x8(convert<Float3>(toPoint));
        // the facet the direction meets, the one in whose plane the point lies best beside an edge, and where in shares
        // of the way to the point
        auto nearest = max(tolerance, depth);
        auto found = facets.size();
        auto share = One<Float>();
        for (auto blockIndex = Zero<ASizeT>(); blockIndex < blocks.size(); ++blockIndex)
        {
            const auto& block = blocks[blockIndex];
            const auto toCorners = block.corners - point3;
            const auto facing = -dot(direction, block.normals);
            // how far the point is off the facets' planes, and the shares of their edges where the direction meets them
            // (barycentric)
            const auto heights = -dot(toCorners, block.normals);
            const auto offsets = abs(heights - facing);
            const auto shares = heights / max(facing, Float8(Tiny));
            const auto fromCorner = direction * shares - toCorners;
            const auto perDoubleArea = Half<Float8>() / max(block.areas, Float8(Tiny));
            const auto first = dot(cross(fromCorner, block.secondEdges), block.normals) * perDoubleArea;
            const auto second = dot(cross(block.firstEdges, fromCorner), block.normals) * perDoubleArea;
            constexpr auto Margin = static_cast<Float>(1e-4);
            const auto inside = (first >= Float8(-Margin)) & (second >= Float8(-Margin))
                & (first + second <= Float8(One<Float>() + Margin));
            const auto holds = inside & (facing > Zero<Float8>()) & (block.areas > Zero<Float8>());
            const auto heldOffsets = select(holds, offsets, Infinity<Float8>());
            const auto lane = argmin(heldOffsets);
            const auto offset = min(heldOffsets);
            if (offset < nearest)
            {
                nearest = offset;
                found = blockIndex * Lanes + lane;
                alignas(YMM_ALIGNMENT) Float laneShares[Lanes];
                store(shares, laneShares);
                share = laneShares[lane];
            }
        }
        if (found == facets.size())
        {
            return Zero<Float>();
        }
        const auto light = view.starts[found + One<ASizeT>()] - view.starts[found];
        const auto onFacet = toPoint * Float4(share);
        const auto distanceSquared = dot3(onFacet, onFacet);
        const auto cosine = -dot3(facets[found].normal, onFacet);
        return light * distanceSquared * std::sqrt(distanceSquared)
            / (view.projectedSolidAngle * facets[found].area * cosine);
    }
}
