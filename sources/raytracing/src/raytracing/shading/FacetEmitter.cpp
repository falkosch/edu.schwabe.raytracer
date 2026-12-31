#include "raytracing/shading/FacetEmitter.h"
#include "../../stdafx.h"

#include "raytracing/geometry/forms/Box.h"
#include "raytracing/geometry/forms/SlabSolid.h"
#include "raytracing/geometry/forms/TruncatedPyramid.h"
#include "raytracing/geometry/forms/csg/CSGLayer.h"
#include "raytracing/geometry/forms/csg/CSGNode.h"
#include "raytracing/geometry/forms/form_facets.h"
#include "raytracing/geometry/forms/goursat_facets.h"
#include "raytracing/geometry/forms/lathe_facets.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"

#include <algorithm>
#include <bit>
#include <cmath>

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

        // The steps around the axis of a lathe's facets that stand for it, as many as fit (but at most these and at
        // least 3), and of those that measure it
        constexpr ASizeT LatheMostAround = 24;
        constexpr ASizeT LatheLeastAround = 3;
        constexpr ASizeT LatheFineAround = 96;

        // How far a lathe's surface lies from its facets of so many steps around, placed by the matrix, at most: their
        // edges are chords of the circles, as far inside them as the sagitta, by the model's longest axis
        [[nodiscard]] Float latheDepth(const Lathe& lathe, const ASizeT around, const MFloat4x4& model) noexcept
        {
            auto radius = Zero<Float>();
            for (const auto& segment : lathe.getSegments())
            {
                radius = max(radius, max(x(segment.from), x(segment.to)));
            }
            const auto scale = max(
                length3(model * OneX<Float4>()), max(length3(model * OneY<Float4>()), length3(model * OneZ<Float4>()))
            );
            return scale * radius * (One<Float>() - std::cos(Pi<Float>() / static_cast<Float>(around)));
        }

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
            const std::vector<primitives::Facet>& facets, const GoursatGeometry& goursat, const MFloat4x4& model
        ) noexcept
        {
            auto depth = Zero<Float>();
            for (const auto& facet : facets)
            {
                const auto middle = (facet.v0 + facet.v1 + facet.v2) / Float4(static_cast<Float>(3));
                const auto beyond = multiplySub(middle, middle, Float4(goursat.hollowness));
                const auto value = dot3(beyond, beyond) - goursat.squaredRadius;
                const auto slope = static_cast<Float>(4) * length3(middle * beyond);
                const auto offset = normalAt(goursat, middle) * Float4(value / max(slope, Tiny));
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

        // The steps around a full turn of a CSG form's facets that stand for it, the most of them that fit, and of
        // those that measure it
        constexpr ASizeT CSGDetails[] = {48, 40, 32, 28, 24, 20, 16, 12, 10, 8, 6, 4};
        constexpr ASizeT CSGFineDetail = 96;

        // A CSG form's facets lie on its surface where they are nearer to it than this share of its extent; they don't
        // stand for it where their area differs from the measured one by more than this share (holes that the facets
        // are too coarse for)
        constexpr auto FlatDepth = static_cast<Float>(1e-4);
        constexpr auto MostAreaScale = static_cast<Float>(0.1);

        // How far the middles of the facets placed by the matrix are from the solid's surface at most, by the bounds of
        // the spans along their normals, and not farther than their longest edges (a line beside the surface)
        [[nodiscard]] Float
        placedDepth(const std::vector<primitives::Facet>& facets, const Form& form, const MFloat4x4& model) noexcept
        {
            auto depth = Zero<Float>();
            for (const auto& facet : facets)
            {
                const auto first = zeroW(facet.v1 - facet.v0);
                const auto second = zeroW(facet.v2 - facet.v0);
                const auto normal = cross3(first, second);
                const auto doubleArea = length3(normal);
                if (!(doubleArea > Tiny))
                {
                    continue;
                }
                const auto unit = normal / Float4(doubleArea);
                const auto middle = (facet.v0 + facet.v1 + facet.v2) / Float4(static_cast<Float>(3));
                const auto reach = max(max(length3(first), length3(second)), length3(second - first));
                SpanList spans;
                form.findSpans(
                    RayCast(
                        Ray(oneW(middle - unit * Float4(reach)), unit), cullingOrientationToMask(Zero<Int>()),
                        Zero<Size2>(), Infinity<Float>()
                    ),
                    spans
                );
                auto offset = reach;
                for (const auto& span : spans)
                {
                    offset = min(offset, vectorization::abs(span.entry.distance - reach));
                    offset = min(offset, vectorization::abs(span.exit.distance - reach));
                }
                depth = max(depth, length3(model * (unit * Float4(offset))));
            }
            return depth;
        }
    }

    std::optional<FacetEmitter> FacetEmitter::of(const Form& form, const MFloat4x4& model, const ASizeT maxFacets)
    {
        std::vector<primitives::Facet> formFacets;
        if (dynamic_cast<const Box*>(&form) || dynamic_cast<const TruncatedPyramid*>(&form)
            || dynamic_cast<const SlabSolid*>(&form))
        {
            // its own faces
            formFacets = raytracer::formFacets(form, Zero<ASizeT>());
        }
        else if (const auto* const mesh = dynamic_cast<const Mesh*>(&form))
        {
            // an open mesh (a sheet, a bowl) glows from both of its sides: each facet again, turned around
            const auto open = mesh->isTwoSided();
            if (mesh->getFaceCount() * (open ? 2 : 1) > maxFacets)
            {
                return std::nullopt;
            }
            formFacets = mesh->getCoveredFacets();
            // none left by its cutouts, or more by the parts they leave
            if (formFacets.empty() || formFacets.size() * (open ? 2 : 1) > maxFacets)
            {
                return std::nullopt;
            }
            if (open)
            {
                const auto fronts = formFacets.size();
                formFacets.reserve(2 * fronts);
                for (auto index = Zero<ASizeT>(); index < fronts; ++index)
                {
                    const auto front = formFacets[index];
                    formFacets.emplace_back(front.v0, front.v2, front.v1);
                }
            }
        }

        FacetEmitter emitter;
        if (const auto* const lathe = dynamic_cast<const Lathe*>(&form))
        {
            const auto segments = max(lathe->getSegments().size(), One<ASizeT>());
            const auto around = min(LatheMostAround, maxFacets / (2 * segments));
            if (around < LatheLeastAround)
            {
                return std::nullopt;
            }
            formFacets = latheFacets(*lathe, around);
            emitter.areaScale =
                placedArea(latheFacets(*lathe, LatheFineAround), model) / max(placedArea(formFacets, model), Tiny);
            emitter.depth = Two<Float>() * latheDepth(*lathe, around, model);
        }
        if (const auto* const goursat = dynamic_cast<const Goursat*>(&form))
        {
            formFacets = goursatFacets(*goursat, GoursatAround, GoursatRings);
            emitter.areaScale =
                placedArea(goursatFacets(*goursat, GoursatFineAround, GoursatFineRings), model)
                / placedArea(formFacets, model);
            emitter.depth = Two<Float>() * placedDepth(formFacets, goursat->geometry, model);
        }
        if (dynamic_cast<const CSGNode*>(&form) || dynamic_cast<const CSGLayer*>(&form))
        {
            for (const auto detail : CSGDetails)
            {
                formFacets = raytracer::formFacets(form, detail);
                if (formFacets.size() <= maxFacets)
                {
                    break;
                }
            }
            if (formFacets.empty() || formFacets.size() > maxFacets)
            {
                return std::nullopt;
            }
            // flat where its operands are
            const auto bounds = form.getBounding();
            const auto extent = length3(model * zeroW(bounds.maximum - bounds.minimum));
            if (const auto depth = placedDepth(formFacets, form, model); depth > FlatDepth * extent)
            {
                emitter.depth = Two<Float>() * depth;
                emitter.areaScale = placedArea(raytracer::formFacets(form, CSGFineDetail), model)
                    / max(placedArea(formFacets, model), Tiny);
                if (!(vectorization::abs(emitter.areaScale - One<Float>()) <= MostAreaScale))
                {
                    return std::nullopt;
                }
            }
        }
        for (const auto& formFacet : formFacets)
        {
            Facet facet{};
            facet.corner = zeroW(model * formFacet.v0);
            facet.firstEdge = zeroW(model * zeroW(formFacet.v1 - formFacet.v0));
            facet.secondEdge = zeroW(model * zeroW(formFacet.v2 - formFacet.v0));
            const auto normal = cross3(facet.firstEdge, facet.secondEdge);
            // a side of no size has facets without area
            if (const auto doubleArea = length3(normal); doubleArea > Tiny)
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
            emitter.blocks.push_back(blockOf(&emitter.facets[first], min(Lanes, emitter.facets.size() - first)));
        }
        return emitter;
    }

    FacetEmitter::Block FacetEmitter::blockOf(const Facet* const facets, const ASizeT count) noexcept
    {
        Float3 corners[Lanes]{};
        Float3 firstEdges[Lanes]{};
        Float3 secondEdges[Lanes]{};
        Float3 normals[Lanes]{};
        auto areas = Zero<Float8>();
        for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
        {
            const auto& [corner, firstEdge, secondEdge, normal, area] = facets[lane];
            corners[lane] = convert<Float3>(corner);
            firstEdges[lane] = convert<Float3>(firstEdge);
            secondEdges[lane] = convert<Float3>(secondEdge);
            normals[lane] = convert<Float3>(normal);
            areas[lane] = area;
        }
        return {Float3x8(corners), Float3x8(firstEdges), Float3x8(secondEdges), Float3x8(normals), areas};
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

    // The same computation as the loop of viewFrom has per block, for a tree's leaves (FacetTreeEmitter). Kept apart
    // from that loop on purpose: with the loop calling this function per block, viewFrom took 32.6 % of the Form Lights
    // scene's busy samples for 30.3 % (18000 samples per build) and the scene 1.3 % more CPU time (paired runs); as a
    // template that hands the light to the loop's body 34.5 %; with the loop's own copy 29.8 % for 30.5 %.
    Float8 FacetEmitter::lightOf(const Block& block, const Float4& point, const Float4& normal) noexcept
    {
        const auto point3 = Float3x8(convert<Float3>(point));
        const auto normal3 = convert<Float3>(normal);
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
        auto light = Zero<Float8>();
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
            light = select(aboveHorizon, select(isFar, farLight, nearLight), Zero<Float8>());
            // those the horizon cuts, one by one
            for (auto cut = static_cast<UInt_32>(isNegative(lit & (lowest < Zero<Float8>())));
                 cut != Zero<UInt_32>(); cut &= cut - One<UInt_32>())
            {
                const auto lane = static_cast<ASizeT>(std::countr_zero(cut));
                const auto corner = zeroW(convert<Float4>(aos(block.corners, lane))) - zeroW(point);
                light[lane] = clippedLight(
                    {corner, corner + zeroW(convert<Float4>(aos(block.firstEdges, lane))),
                     corner + zeroW(convert<Float4>(aos(block.secondEdges, lane)))},
                    normal
                );
            }
        }
        return light;
    }

    // The loop's body is lightOf's computation, inline here (see there for the measurement)
    void FacetEmitter::weigh(const std::span<const Float> perFacet)
    {
        weights.clear();
        if (perFacet.empty())
        {
            return;
        }
        weights.assign(blocks.size(), One<Float8>());
        for (auto facet = Zero<ASizeT>(); facet < min(perFacet.size(), blocks.size() * Lanes); ++facet)
        {
            weights[facet / Lanes][facet % Lanes] = perFacet[facet];
        }
    }

    FacetEmitter::View FacetEmitter::viewFrom(const Float4& point, const Float4& normal) const noexcept
    {
        View view;
        const auto point3 = Float3x8(convert<Float3>(point));
        const auto normal3 = convert<Float3>(normal);
        Float8 light;
        auto whole = Zero<Float>();
        // the facets' weights, and their light without them
        const auto* const blockWeights = weights.empty() ? nullptr : weights.data();
        auto plain = Zero<Float8>();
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
            light = Zero<Float8>();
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
                light = select(aboveHorizon, select(isFar, farLight, nearLight), Zero<Float8>());
                // those the horizon cuts, one by one
                for (auto cut = static_cast<UInt_32>(isNegative(lit & (lowest < Zero<Float8>())));
                     cut != Zero<UInt_32>(); cut &= cut - One<UInt_32>())
                {
                    const auto lane = static_cast<ASizeT>(std::countr_zero(cut));
                    const auto& facet = facets[blockIndex * Lanes + lane];
                    const auto corner = facet.corner - zeroW(point);
                    light[lane] =
                        clippedLight({corner, corner + facet.firstEdge, corner + facet.secondEdge}, normal);
                }
            }
            if (blockWeights)
            {
                plain += light;
                light = light * blockWeights[blockIndex];
            }
            for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
            {
                view.starts[blockIndex * Lanes + lane] = whole;
                whole += light[lane];
            }
        }
        view.starts[blocks.size() * Lanes] = whole;
        view.weightedSolidAngle = areaScale * whole;
        view.projectedSolidAngle = blockWeights ? areaScale * horizontalSum(plain) : view.weightedSolidAngle;
        return view;
    }

    FacetEmitter::Samples FacetEmitter::sample(
        const View& view, const Float4& point, const Float8& xiX, const Float8& xiY
    ) const noexcept
    {
        const auto whole = view.starts[blocks.size() * Lanes];
        const auto places = xiX * Float8(whole);
        Float3 corners[Lanes];
        Float3 firstEdges[Lanes];
        Float3 secondEdges[Lanes];
        Float3 normals[Lanes];
        // where each lane's facet begins among the places, the light it has and its area
        Float8 begins, lights, areas;
        auto facetWeights = One<Float8>();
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
            const auto& [corner, firstEdge, secondEdge, normal, area] = facets[index];
            corners[lane] = convert<Float3>(corner - zeroW(point));
            firstEdges[lane] = convert<Float3>(firstEdge);
            secondEdges[lane] = convert<Float3>(secondEdge);
            normals[lane] = convert<Float3>(normal);
            begins[lane] = starts[index];
            lights[lane] = light;
            areas[lane] = area;
            if (!weights.empty())
            {
                facetWeights[lane] = weights[index / Lanes][index % Lanes];
            }
        }
        const auto lit = lights > Zero<Float8>();
        const auto within = select(lit, (places - begins) / lights, Zero<Float8>());
        const auto areasPerShare = select(lit, areas * Float8(view.weightedSolidAngle) / lights, Zero<Float8>());
        // equal areas of a triangle by the square root of one variable
        const auto roots = sqrt(clamp(within, Zero<Float8>(), One<Float8>()));
        const auto alongSecond = roots * xiY;
        const auto toPoints = multiplyAdd(
            Float3x8(secondEdges), alongSecond,
            multiplyAdd(Float3x8(firstEdges), roots - alongSecond, Float3x8(corners))
        );
        const auto distancesSquared = dot(toPoints, toPoints);
        const auto facing = max(-dot(toPoints, Float3x8(normals)), Zero<Float8>());
        return {
            toPoints,
            areasPerShare * facing / max(distancesSquared * sqrt(distancesSquared), Float8(Tiny)), facetWeights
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
            const auto& [corners, firstEdges, secondEdges, normals, areas] = blocks[blockIndex];
            const auto toCorners = corners - point3;
            const auto facing = -dot(direction, normals);
            // how far the point is off the facets' planes, and the shares of their edges where the direction meets them
            // (barycentric)
            const auto heights = -dot(toCorners, normals);
            const auto offsets = abs(heights - facing);
            const auto shares = heights / max(facing, Float8(Tiny));
            const auto fromCorner = direction * shares - toCorners;
            const auto perDoubleArea = Half<Float8>() / max(areas, Float8(Tiny));
            const auto first = dot(cross(fromCorner, secondEdges), normals) * perDoubleArea;
            const auto second = dot(cross(firstEdges, fromCorner), normals) * perDoubleArea;
            constexpr auto Margin = static_cast<Float>(1e-4);
            const auto inside = (first >= Float8(-Margin)) & (second >= Float8(-Margin))
                & (first + second <= Float8(One<Float>() + Margin));
            const auto holds = inside & (facing > Zero<Float8>()) & (areas > Zero<Float8>());
            const auto heldOffsets = select(holds, offsets, Infinity<Float8>());
            const auto lane = argmin(heldOffsets);
            if (const auto offset = min(heldOffsets); offset < nearest)
            {
                nearest = offset;
                found = blockIndex * Lanes + lane;
                share = shares[lane];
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
            / (view.weightedSolidAngle * facets[found].area * cosine);
    }
}
