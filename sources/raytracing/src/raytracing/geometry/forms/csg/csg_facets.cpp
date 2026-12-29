#include "raytracing/geometry/forms/csg/csg_facets.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/Plane.h"
#include "raytracing/geometry/forms/form_facets.h"

#include <array>
#include <cmath>
#include <functional>

namespace raytracer
{
    namespace
    {
        // Whether the part of an operand's surface at a point belongs to the CSG form's surface, from the points just
        // beyond it (the point and the offset along the operand's outward normal) and just before it
        using Keep = std::function<bool(const Float4&, const Float4&)>;

        // What of a facet lies on the surface
        enum class Part : UInt_8
        {
            None,
            Whole,
            Some
        };

        // How often a facet is divided at most
        constexpr ASizeT MostDivisions = 40;

        // The steps that narrow where an edge crosses the other surface
        constexpr ASizeT CrossingSteps = 16;

        // A facet's points that are tried lie so many steps apart, and not farther than this share of the smallest
        // extent of a solid near it (a hole between them would be missed), in at most so many rows
        constexpr auto CoarseSteps = static_cast<Float>(2);
        constexpr auto CoarseExtent = static_cast<Float>(0.4);
        constexpr ASizeT MostRows = 32;

        // A crossing is straight where the facet's points are on their sides of its line, but those within so many
        // steps of it; facets of fewer steps than the least aren't divided
        constexpr auto StraightSteps = static_cast<Float>(0.05);
        constexpr auto LeastSteps = static_cast<Float>(0.25);

        // How far beyond and before a surface's point the other operands are asked, per the form's largest extent
        constexpr auto OffsetExtent = static_cast<Float>(1e-4);

        // Whether the point lies inside the operand (a node's or a layer's), by the spans of a line through it
        template <typename Operand> [[nodiscard]] bool inside(const Operand& operand, const Float4& point) noexcept
        {
            // askew, so that it doesn't run along the faces and edges of forms in their usual poses
            const auto direction = Float4(
                static_cast<Float>(0.3713), static_cast<Float>(0.7428), static_cast<Float>(0.5571), Zero<Float>()
            );
            const RayCast rayCast(
                Ray(oneW(point), direction), cullingOrientationToMask(Zero<Int>()), Zero<Size2>(), Infinity<Float>()
            );
            SpanList spans;
            operand.getForm().findSpans(operand.toFormSpace(rayCast), spans);
            return !spans.empty() && !(spans.begin()->entry.distance > Zero<Float>());
        }

        [[nodiscard]] bool contains(const AxisAlignedBoundingBox& box, const Float4& point) noexcept
        {
            return allTrue3(point >= box.minimum) && allTrue3(point <= box.maximum);
        }

        // Whether an operand's surface at a point is the CSG form's, of count operands of which in(j, point) tells
        // whether a point lies in operand j, cutout(j) whether j is subtracted and combined(states) whether a point
        // of those states lies in the form. The form is asked just beyond the point and just before it, where the
        // own operand is taken as it should be (facets between a curved surface's points lie inside it): the surface
        // is the form's where the solid lies before it and nothing beyond it, for a subtracted operand the other way
        // round. Other operands may have their surface in the same place (a face two boxes share, a hole's end in
        // the face it is cut from): then the states tell which of them the form's surface is, if any, and of those
        // that face the same way the first one has it.
        template <typename In, typename Cutout, typename Combined>
        [[nodiscard]] bool isSurface(
            const ASizeT own, const ASizeT count, const Float4& point, const Float4& offset, const In& in,
            const Cutout& cutout, const Combined& combined
        )
        {
            std::array<UInt_8, MostFacetedOperands> beyond{};
            std::array<UInt_8, MostFacetedOperands> before{};
            for (auto j = Zero<ASizeT>(); j < count; ++j)
            {
                beyond[j] = j != own && in(j, point + offset) ? 1 : 0;
                before[j] = j == own || in(j, point - offset) ? 1 : 0;
            }
            const auto solidBeyond = combined(beyond);
            const auto solidBefore = combined(before);
            // whether the form's surface here is that of an operand whose outward normal is along the offset or not
            const auto faces = [&](const ASizeT j, const bool along)
            {
                return cutout(j) != along ? solidBefore && !solidBeyond : solidBeyond && !solidBefore;
            };
            if (!faces(own, true))
            {
                return false;
            }
            for (auto j = Zero<ASizeT>(); j < own; ++j)
            {
                if (beyond[j] != before[j] && faces(j, beyond[j] == 0))
                {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] Float longestEdge(const Facet& facet) noexcept
        {
            return max(
                max(length3(zeroW(facet.v1 - facet.v0)), length3(zeroW(facet.v2 - facet.v1))),
                length3(zeroW(facet.v0 - facet.v2))
            );
        }

        // The parts of facets on a CSG form's surface
        struct Cutter
        {
            Keep keep;
            // the boxes of the solids whose surfaces may cross the facets, and whether one of them is everywhere
            std::vector<AxisAlignedBoundingBox> others;
            bool everywhere;
            Float step;
            bool flipped;
            std::vector<Facet>* facetsOut;
            // how far beyond a surface's point the others are asked, and of the facet at work: along its normal
            Float distance;
            Float4 offset{};

            [[nodiscard]] bool onSurface(const Float4& point) const
            {
                return keep(point, offset);
            }

            void add(const Float4& a, const Float4& b, const Float4& c) const
            {
                if (flipped)
                {
                    facetsOut->emplace_back(a, c, b);
                }
                else
                {
                    facetsOut->emplace_back(a, b, c);
                }
            }

            // How far apart the facet's points are tried: 0 where no other solid is near it
            [[nodiscard]] Float spacingNear(const Facet& facet) const noexcept
            {
                auto spacing = everywhere ? CoarseSteps * step : Zero<Float>();
                const auto box = bounding(facet);
                for (const auto& other : others)
                {
                    if (overlaps(box, other))
                    {
                        const auto sizes = extents(other);
                        const auto smallest = CoarseExtent * min(min(x(sizes), y(sizes)), z(sizes));
                        const auto finest = min(CoarseSteps * step, max(smallest, LeastSteps * step));
                        spacing = spacing > Zero<Float>() ? min(spacing, finest) : finest;
                    }
                }
                return spacing;
            }

            // Where the edge from a kept point to one that isn't crosses the other surface
            [[nodiscard]] Float4 crossing(Float4 kept, Float4 dropped) const
            {
                for (auto narrowing = Zero<ASizeT>(); narrowing < CrossingSteps; ++narrowing)
                {
                    const auto middle = Half<Float4>() * (kept + dropped);
                    if (onSurface(middle))
                    {
                        kept = middle;
                    }
                    else
                    {
                        dropped = middle;
                    }
                }
                return Half<Float4>() * (kept + dropped);
            }

            // The facet's two parts to either side of the middle of its longest edge
            [[nodiscard]] Part divide(const Facet& facet, const ASizeT divisions) const
            {
                // turned so that the longest edge is the one opposite the first corner
                const Float4 points[3] = {facet.v0, facet.v1, facet.v2};
                auto apex = Zero<ASizeT>();
                auto longest = Zero<Float>();
                for (auto corner = Zero<ASizeT>(); corner < 3; ++corner)
                {
                    const auto edge = length3(zeroW(points[(corner + 2) % 3] - points[(corner + 1) % 3]));
                    if (edge > longest)
                    {
                        longest = edge;
                        apex = corner;
                    }
                }
                const auto& a = points[apex];
                const auto& b = points[(apex + 1) % 3];
                const auto& c = points[(apex + 2) % 3];
                const auto middle = Half<Float4>() * (b + c);
                const Facet parts[2] = {Facet(a, b, middle), Facet(a, middle, c)};
                const Part found[2] = {cut(parts[0], divisions + 1), cut(parts[1], divisions + 1)};
                if (found[0] == found[1] && found[0] != Part::Some)
                {
                    return found[0];
                }
                for (auto part = Zero<ASizeT>(); part < 2; ++part)
                {
                    if (found[part] == Part::Whole)
                    {
                        add(parts[part].v0, parts[part].v1, parts[part].v2);
                    }
                }
                return Part::Some;
            }

            // Whether the line between the crossings of the edges from the corner that is apart divides the facet as
            // its points are: those on the corner's side as the corner, the others not (but those near the line)
            [[nodiscard]] bool dividesBy(
                const Float4& apart, const bool apartKept, const Float4& onFirst, const Float4& onLast,
                const std::vector<Float4>& points, const std::vector<bool>& kept
            ) const
            {
                const auto along = zeroW(onLast - onFirst);
                const auto length = length3(along);
                if (!(length > Zero<Float>()))
                {
                    return false;
                }
                // across the line in the facet's plane, towards the corner
                const auto towards = zeroW(apart - onFirst);
                const auto across = normalize3(towards - along * Float4(dot3(towards, along) / (length * length)));
                // the surface's crossing runs within the line's margin
                const auto margin = across * Float4(StraightSteps * step);
                for (const auto share : {static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.75)})
                {
                    const auto on = onFirst + along * Float4(share);
                    if (onSurface(on + margin) != apartKept || onSurface(on - margin) == apartKept)
                    {
                        return false;
                    }
                }
                for (auto index = Zero<ASizeT>(); index < points.size(); ++index)
                {
                    const auto height = dot3(zeroW(points[index] - onFirst), across);
                    if (vectorization::abs(height) > StraightSteps * step
                        && kept[index] != ((height > Zero<Float>()) == apartKept))
                    {
                        return false;
                    }
                }
                return true;
            }

            // Adds the facet's parts on the surface, unless that is all of it or nothing
            [[nodiscard]] Part cut(const Facet& facet, const ASizeT divisions) const
            {
                const auto third = static_cast<Float>(1.0 / 3.0);
                const auto center = (facet.v0 + facet.v1 + facet.v2) * Float4(third);
                const auto spacing = spacingNear(facet);
                if (!(spacing > Zero<Float>()))
                {
                    return onSurface(center) ? Part::Whole : Part::None;
                }
                // its corners first, then points all over it
                const auto size = longestEdge(facet);
                const auto rows = clamp(static_cast<ASizeT>(std::ceil(size / spacing)), Two<ASizeT>(), MostRows);
                std::vector<Float4> points{facet.v0, facet.v1, facet.v2, center};
                for (auto row = Zero<ASizeT>(); row <= rows; ++row)
                {
                    for (auto column = Zero<ASizeT>(); column + row <= rows; ++column)
                    {
                        if ((row == 0 && (column == 0 || column == rows)) || row == rows)
                        {
                            continue;
                        }
                        const auto u = static_cast<Float>(column) / static_cast<Float>(rows);
                        const auto v = static_cast<Float>(row) / static_cast<Float>(rows);
                        points.push_back(
                            facet.v0 + (facet.v1 - facet.v0) * Float4(u) + (facet.v2 - facet.v0) * Float4(v)
                        );
                    }
                }
                std::vector<bool> kept;
                auto all = true;
                auto none = true;
                for (const auto& point : points)
                {
                    kept.push_back(onSurface(point));
                    all = all && kept.back();
                    none = none && !kept.back();
                }
                if (all || none)
                {
                    return all ? Part::Whole : Part::None;
                }
                const auto corners = static_cast<ASizeT>(kept[0]) + static_cast<ASizeT>(kept[1])
                    + static_cast<ASizeT>(kept[2]);
                const auto divisible = divisions < MostDivisions && size > LeastSteps * step;
                if (corners == 0 || corners == 3)
                {
                    if (divisible)
                    {
                        return divide(facet, divisions);
                    }
                    return corners == 3 ? Part::Whole : Part::None;
                }
                // turned so that the corner that differs from the two others comes first
                auto apart = Zero<ASizeT>();
                while (kept[apart] != (corners == 1))
                {
                    ++apart;
                }
                const auto& a = points[apart];
                const auto& b = points[(apart + 1) % 3];
                const auto& c = points[(apart + 2) % 3];
                const auto onFirst = corners == 1 ? crossing(a, b) : crossing(b, a);
                const auto onLast = corners == 1 ? crossing(a, c) : crossing(c, a);
                // a crossing that isn't straight is cut in smaller facets
                if (divisible && (size > step || rows > 2)
                    && !dividesBy(a, corners == 1, onFirst, onLast, points, kept)) {
                  return divide(facet, divisions);
                }
                if (corners == 1)
                {
                    add(a, onFirst, onLast);
                }
                else
                {
                    add(onFirst, b, c);
                    add(onFirst, c, onLast);
                }
                return Part::Some;
            }

            void cutAll(const std::vector<Facet>& facets)
            {
                for (const auto& facet : facets)
                {
                    // (its parts lie in its plane)
                    const auto normal = cross3(zeroW(facet.v1 - facet.v0), zeroW(facet.v2 - facet.v0));
                    const auto length = length3(normal);
                    if (!(length > Zero<Float>()))
                    {
                        continue;
                    }
                    offset = normal * Float4(distance / length);
                    if (cut(facet, Zero<ASizeT>()) == Part::Whole)
                    {
                        add(facet.v0, facet.v1, facet.v2);
                    }
                }
            }
        };

        // The facets brought into the space the matrix leads to, turned around where it mirrors
        [[nodiscard]] std::vector<Facet> placedFacets(std::vector<Facet> facets, const MFloat4x4& model)
        {
            const auto mirrored =
                dot3(cross3(model * OneX<Float4>(), model * OneY<Float4>()), model * OneZ<Float4>()) < Zero<Float>();
            for (auto& facet : facets)
            {
                facet = mirrored
                            ? Facet(model * oneW(facet.v0), model * oneW(facet.v2), model * oneW(facet.v1))
                            : Facet(model * oneW(facet.v0), model * oneW(facet.v1), model * oneW(facet.v2));
            }
            return facets;
        }

        // The largest extent of the box
        [[nodiscard]] Float largestExtent(const AxisAlignedBoundingBox& box) noexcept
        {
            const auto sizes = extents(box);
            return max(max(x(sizes), y(sizes)), z(sizes));
        }

        // A square in the operand's plane, in the node's space, that reaches beyond the box
        [[nodiscard]] std::vector<Facet>
        planeFacets(const CSGOperand& operand, const Plane& plane, const AxisAlignedBoundingBox& box)
        {
            const auto& model = operand.getModelMatrix();
            const auto normal = zeroW(plane.plane.normalDistance);
            const auto anchor = model * oneW(-normal * wwww(plane.plane.normalDistance));
            // across the plane: the axis the normal has the least of, and what is across both
            const auto size = vectorization::abs(normal);
            const auto axis = x(size) <= y(size) && x(size) <= z(size) ? OneX<Float4>()
                              : y(size) <= z(size)                     ? OneY<Float4>()
                                                                       : OneZ<Float4>();
            const auto first = normalize3(zeroW(model * cross3(normal, axis)));
            const auto tilted = zeroW(model * cross3(normal, cross3(normal, axis)));
            const auto second = normalize3(tilted - first * dot3v(first, tilted));
            const auto middle = center(box);
            const auto offset = zeroW(middle - anchor);
            const auto nearest = anchor + first * dot3v(first, offset) + second * dot3v(second, offset);
            const auto reach = Float4(length3(zeroW(extents(box))));
            const auto a = nearest - first * reach - second * reach;
            const auto b = nearest + first * reach - second * reach;
            const auto c = nearest + first * reach + second * reach;
            const auto d = nearest - first * reach + second * reach;
            // the half-space lies behind the side that is seen counterclockwise
            const auto towards = normalize3(cross3(first, second)) * Float4(static_cast<Float>(1e-3)) * reach;
            if (inside(operand, nearest + towards))
            {
                return {Facet(a, c, b), Facet(a, d, c)};
            }
            return {Facet(a, b, c), Facet(a, c, d)};
        }

        [[nodiscard]] std::vector<Facet>
        operandFacets(const CSGOperand& operand, const ASizeT detail, const AxisAlignedBoundingBox& box)
        {
            if (const auto* const plane = dynamic_cast<const Plane*>(&operand.getForm()))
            {
                return planeFacets(operand, *plane, box);
            }
            return placedFacets(formFacets(operand.getForm(), detail), operand.getModelMatrix());
        }
    }

    std::vector<Facet> csgFacets(const CSGNode& node, const ASizeT detail)
    {
        std::vector<Facet> facets;
        if (node.isInfinite())
        {
            return facets;
        }
        const auto box = node.getBounding();
        const auto step = Pi<Float>() * largestExtent(box) / static_cast<Float>(max(detail, One<ASizeT>()));
        const auto operation = node.getOperation();
        const auto distance = OffsetExtent * largestExtent(box);
        const std::array operands{&node.getFirst(), &node.getSecond()};
        const auto in = [&operands](const ASizeT j, const Float4& point)
        {
            return inside(*operands[j], point);
        };
        const auto cutout = [operation](const ASizeT j)
        {
            return j == One<ASizeT>() && operation == CSGOperation::Difference;
        };
        const auto combined = [operation](const std::array<UInt_8, MostFacetedOperands>& states)
        {
            const auto first = states[0] != 0;
            const auto second = states[1] != 0;
            return operation == CSGOperation::Union          ? first || second
                   : operation == CSGOperation::Intersection ? first && second
                                                             : first && !second;
        };
        for (auto own = Zero<ASizeT>(); own < operands.size(); ++own)
        {
            const auto& other = *operands[One<ASizeT>() - own];
            const auto unbounded = other.getForm().isInfinite();
            Cutter cutter{
                [&, own](const Float4& point, const Float4& offset)
                {
                    return isSurface(own, operands.size(), point, offset, in, cutout, combined);
                },
                unbounded ? std::vector<AxisAlignedBoundingBox>{}
                          : std::vector<AxisAlignedBoundingBox>{other.getBounding()},
                unbounded, step, cutout(own), &facets, distance
            };
            cutter.cutAll(operandFacets(*operands[own], detail, box));
        }
        return facets;
    }

    std::vector<Facet> csgFacets(const CSGLayer& layer, const ASizeT detail)
    {
        std::vector<Facet> facets;
        const auto operands = layer.getOperands();
        if (layer.isInfinite() || operands.size() > MostFacetedOperands)
        {
            return facets;
        }
        const auto step =
            Pi<Float>() * largestExtent(layer.getBounding()) / static_cast<Float>(max(detail, One<ASizeT>()));
        const auto distance = OffsetExtent * largestExtent(layer.getBounding());
        const auto in = [&operands](const ASizeT j, const Float4& point)
        {
            return contains(operands[j].getBounding(), point) && inside(operands[j], point);
        };
        const auto cutout = [&operands](const ASizeT j)
        {
            return operands[j].isCutout();
        };
        // in a positive and in no cutout
        const auto combined = [&operands](const std::array<UInt_8, MostFacetedOperands>& states)
        {
            auto positive = false;
            for (auto j = Zero<ASizeT>(); j < operands.size(); ++j)
            {
                if (states[j] != 0)
                {
                    if (operands[j].isCutout())
                    {
                        return false;
                    }
                    positive = true;
                }
            }
            return positive;
        };
        for (auto own = Zero<ASizeT>(); own < operands.size(); ++own)
        {
            const auto& operand = operands[own];
            std::vector<AxisAlignedBoundingBox> others;
            for (const auto& other : operands)
            {
                if (&other != &operand)
                {
                    others.push_back(other.getBounding());
                }
            }
            Cutter cutter{
                [&, own](const Float4& point, const Float4& offset)
                {
                    return isSurface(own, operands.size(), point, offset, in, cutout, combined);
                },
                std::move(others), false, step, operand.isCutout(), &facets, distance
            };
            cutter.cutAll(placedFacets(formFacets(operand.getForm(), detail), operand.getModelMatrix()));
        }
        return facets;
    }
}
