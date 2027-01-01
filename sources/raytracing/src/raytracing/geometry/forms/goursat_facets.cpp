#include "raytracing/geometry/forms/goursat_facets.h"
#include "../../../stdafx.h"

#include <bit>
#include <cassert>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // The steps that halve the angle to a hole's edge
        constexpr int EdgeSteps = 24;

        // Where a ray from the center meets the surface: at the distances t with s t^4 - 2 h t^2 + 3 h^2 - r^2 = 0, s
        // the sum of the direction's fourth powers. It doesn't where s is beyond an edge, which lies at the holes'.
        struct Sheets
        {
            Float hollowness;
            Float product;

            explicit Sheets(const GoursatGeometry& goursat) noexcept
                : hollowness(goursat.hollowness),
                  product(static_cast<Float>(3) * sqr(goursat.hollowness) - goursat.squaredRadius)
            {
            }

            // the greatest sum of fourth powers with a crossing
            [[nodiscard]] Float edge() const noexcept
            {
                return product > Zero<Float>() ? sqr(hollowness) / product : Infinity<Float>();
            }

            // Whether the surface has an inner side that shows: from the holes' edges on inwards
            [[nodiscard]] bool open() const noexcept
            {
                return edge() < One<Float>();
            }

            // rim: the direction is a hole's edge, where the two sheets meet in one point (found by bisection, it
            // is off the edge by a rounding, and the root of that put the sheets' points 2e-4 apart)
            [[nodiscard]] Float4 pointAt(const Float4& direction, const bool inner, const bool rim) const noexcept
            {
                const auto squares = direction * direction;
                const auto fourthPowers = dot3(squares, squares);
                const auto root = rim
                    ? Zero<Float>()
                    : std::sqrt(max(sqr(hollowness) - product * fourthPowers, Zero<Float>()));
                const auto squaredDistance = (hollowness + (inner ? -root : root)) / fourthPowers;
                return oneW(direction * Float4(std::sqrt(max(squaredDistance, Zero<Float>()))));
            }
        };
    }

    std::vector<Facet> goursatFacets(const Goursat& goursat, const ASizeT asked, const ASizeT rings)
    {
        assert(asked >= 3 && rings >= One<ASizeT>());
        const Sheets sheets(goursat.geometry);
        const auto edge = sheets.edge();
        // An octant's side ends at the three axes, a third of a turn apart: a meridian towards each, so that the
        // octants around an axis meet in it (between two meridians beside it their chord cut the corner off)
        constexpr auto Corners = ASizeT{3};
        const auto perCorner = max((asked + Corners - One<ASizeT>()) / Corners, Two<ASizeT>());
        const auto around = perCorner * Corners;

        // The directions of the positive octant: from the diagonal on by an angle towards a side
        const auto diagonal = normalize3(Float4(One<Float>(), One<Float>(), One<Float>(), Zero<Float>()));
        const auto towardsX = normalize3(OneX<Float4>() - diagonal * Float4(x(diagonal)));
        const auto beside = cross3(diagonal, towardsX);
        const auto sideAt = [&](const Float turned)
        {
            return towardsX * Float4(std::cos(turned)) + beside * Float4(std::sin(turned));
        };
        // the fourth powers where a meridian meets the octant's side, the plane in which its first component is 0
        const auto atSide = [&](const Float turned)
        {
            const auto side = sideAt(turned);
            const auto angle = std::atan2(x(diagonal), max3(-side));
            const auto direction = diagonal * Float4(std::cos(angle)) + side * Float4(std::sin(angle));
            return dot3(direction * direction, direction * direction);
        };
        // An open surface's holes lie around the axes. Where a hole's rim crosses the octants' sides, a sixth of a
        // turn from an axis at most, a meridian ends in the crossing: on the side and on the rim, where the outer
        // and the inner sheet meet. Those between two crossings around an axis end on the rim, the others on the
        // side, so that no facet has corners on both (their chords left the loop between them open, on both sheets).
        // No crossing where the surface is closed, or where the holes take all of the sides (eight parts)
        const auto third = Two<Float>() * Pi<Float>() / static_cast<Float>(Corners);
        auto fromAxis = Zero<Float>();
        if (sheets.open() && atSide(Half<Float>() * third) < edge)
        {
            // (the bound that lies in the hole: there the two sheets' points are one, pointAt's root is 0)
            auto beyond = Half<Float>() * third;
            for (auto step = 0; step < EdgeSteps; ++step)
            {
                const auto middle = Half<Float>() * (fromAxis + beyond);
                (atSide(middle) > edge ? fromAxis : beyond) = middle;
            }
        }
        // per axis the meridians of the hole around it, and of the side up to the next one
        const auto holeShare = Two<Float>() * fromAxis / third;
        const auto ofHole = fromAxis > Zero<Float>()
            ? clamp(
                static_cast<ASizeT>(std::lround(holeShare * static_cast<Float>(perCorner))), One<ASizeT>(),
                perCorner - One<ASizeT>()
            )
            : Zero<ASizeT>();
        const auto ofSide = perCorner - ofHole;
        std::vector<Float4> directions;
        directions.reserve(around * rings);
        // whether a meridian's last ring lies on a hole's rim
        std::vector<bool> endsOnRim;
        endsOnRim.reserve(around);
        for (auto turn = Zero<ASizeT>(); turn < around; ++turn)
        {
            // from a crossing behind an axis along the side to the one before the next axis, then around that
            const auto corner = turn / perCorner;
            const auto step = turn % perCorner;
            const auto alongSide = third - Two<Float>() * fromAxis;
            const auto turned = static_cast<Float>(corner) * third + fromAxis
                + (step <= ofSide
                       ? alongSide * static_cast<Float>(step) / static_cast<Float>(ofSide)
                       : alongSide
                           + Two<Float>() * fromAxis * static_cast<Float>(step - ofSide)
                               / static_cast<Float>(max(ofHole, One<ASizeT>())));
            const auto crossing = ofHole > Zero<ASizeT>() && (step == Zero<ASizeT>() || step == ofSide);
            const auto side = sideAt(turned);
            const auto directionAt = [&](const Float angle)
            {
                return zeroW(diagonal * Float4(std::cos(angle)) + side * Float4(std::sin(angle)));
            };
            // the octant ends where the first component is 0, a hole begins where the fourth powers reach the edge
            const auto steepest = max3(-side);
            auto last = std::atan2(x(diagonal), steepest);
            const auto fourthPowersAt = [&](const Float angle)
            {
                const auto direction = directionAt(angle);
                return dot3(direction * direction, direction * direction);
            };
            // (a crossing's meridian ends on the side, where it is at the rim too)
            const auto inHole = !crossing && fourthPowersAt(last) > edge;
            endsOnRim.push_back(crossing || inHole);
            if (inHole)
            {
                auto inside = Zero<Float>();
                for (auto step = 0; step < EdgeSteps; ++step)
                {
                    const auto middle = Half<Float>() * (inside + last);
                    (fourthPowersAt(middle) > edge ? last : inside) = middle;
                }
            }
            for (auto ring = Zero<ASizeT>(); ring < rings; ++ring)
            {
                // closer towards the edge, where the surface turns round
                const auto share = static_cast<Float>(ring + One<ASizeT>()) / static_cast<Float>(rings);
                directions.push_back(directionAt(last * std::sin(Half<Float>() * Pi<Float>() * share)));
            }
        }

        std::vector<Facet> facets;
        // The meridians turn counterclockwise around the diagonal as seen from outside, so a fan's facets are wound
        // that way as they come; a mirrored octant's the other way round, and the inner sheet's, whose outside is the
        // hollow. (By the surface's normal at a facet's middle, a sliver beside a small hole was turned by the sign
        // of a rounding, and its edges stood open.)
        auto turned = false;
        const auto add = [&](const Float4& a, const Float4& b, const Float4& c)
        {
            facets.emplace_back(a, turned ? c : b, turned ? b : c);
        };
        for (auto octant = 0; octant < 8; ++octant)
        {
            const auto sides = Float4(
                octant & 1 ? NegativeOne<Float>() : One<Float>(), octant & 2 ? NegativeOne<Float>() : One<Float>(),
                octant & 4 ? NegativeOne<Float>() : One<Float>(), One<Float>()
            );
            for (auto inner = 0; inner < (sheets.open() ? 2 : 1); ++inner)
            {
                turned = ((std::popcount(static_cast<unsigned>(octant)) & 1) != 0) != (inner == 1);
                const auto pointOf = [&](const Float4& direction, const bool rim)
                {
                    return sheets.pointAt(direction, inner == 1, rim) * sides;
                };
                const auto pointAt = [&](const ASizeT turn, const ASizeT ring)
                {
                    return pointOf(directions[turn * rings + ring], ring + One<ASizeT>() == rings && endsOnRim[turn]);
                };
                const auto middle = pointOf(diagonal, false);
                for (auto turn = Zero<ASizeT>(); turn < around; ++turn)
                {
                    const auto next = (turn + One<ASizeT>()) % around;
                    auto here = pointAt(turn, Zero<ASizeT>());
                    auto there = pointAt(next, Zero<ASizeT>());
                    add(middle, here, there);
                    for (auto ring = One<ASizeT>(); ring < rings; ++ring)
                    {
                        const auto hereOut = pointAt(turn, ring);
                        const auto thereOut = pointAt(next, ring);
                        add(here, hereOut, thereOut);
                        add(here, thereOut, there);
                        here = hereOut;
                        there = thereOut;
                    }
                }
            }
        }
        return facets;
    }
}
