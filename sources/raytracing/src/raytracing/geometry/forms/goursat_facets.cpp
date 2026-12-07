#include "raytracing/geometry/forms/goursat_facets.h"
#include "../../../stdafx.h"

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

            [[nodiscard]] Float4 pointAt(const Float4& direction, const bool inner) const noexcept
            {
                const auto squares = direction * direction;
                const auto fourthPowers = dot3(squares, squares);
                const auto root = std::sqrt(max(sqr(hollowness) - product * fourthPowers, Zero<Float>()));
                const auto squaredDistance = (hollowness + (inner ? -root : root)) / fourthPowers;
                return oneW(direction * Float4(std::sqrt(max(squaredDistance, Zero<Float>()))));
            }
        };
    }

    std::vector<Facet> goursatFacets(const Goursat& goursat, const ASizeT around, const ASizeT rings)
    {
        assert(around >= 3 && rings >= One<ASizeT>());
        const Sheets sheets(goursat.geometry);
        const auto edge = sheets.edge();

        // The directions of the positive octant: from the diagonal on by an angle towards a side
        const auto diagonal = normalize3(Float4(One<Float>(), One<Float>(), One<Float>(), Zero<Float>()));
        const auto towardsX = normalize3(OneX<Float4>() - diagonal * Float4(x(diagonal)));
        const auto beside = cross3(diagonal, towardsX);
        std::vector<Float4> directions;
        directions.reserve(around * rings);
        for (auto turn = Zero<ASizeT>(); turn < around; ++turn)
        {
            const auto turned =
                Two<Float>() * Pi<Float>() * static_cast<Float>(turn) / static_cast<Float>(around);
            const auto side = towardsX * Float4(std::cos(turned)) + beside * Float4(std::sin(turned));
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
            if (fourthPowersAt(last) > edge)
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
        const auto add = [&](const Float4& a, const Float4& b, const Float4& c)
        {
            const auto outwards = normalAt(goursat.geometry, (a + b + c) / Float4(static_cast<Float>(3)));
            const auto counterclockwise = dot3(cross3(b - a, c - a), outwards) > Zero<Float>();
            facets.emplace_back(a, counterclockwise ? b : c, counterclockwise ? c : b);
        };
        for (auto octant = 0; octant < 8; ++octant)
        {
            const auto sides = Float4(
                octant & 1 ? NegativeOne<Float>() : One<Float>(), octant & 2 ? NegativeOne<Float>() : One<Float>(),
                octant & 4 ? NegativeOne<Float>() : One<Float>(), One<Float>()
            );
            for (auto inner = 0; inner < (sheets.open() ? 2 : 1); ++inner)
            {
                const auto pointAt = [&](const Float4& direction)
                {
                    return sheets.pointAt(direction, inner == 1) * sides;
                };
                const auto middle = pointAt(diagonal);
                for (auto turn = Zero<ASizeT>(); turn < around; ++turn)
                {
                    const auto next = (turn + One<ASizeT>()) % around;
                    auto here = pointAt(directions[turn * rings]);
                    auto there = pointAt(directions[next * rings]);
                    add(middle, here, there);
                    for (auto ring = One<ASizeT>(); ring < rings; ++ring)
                    {
                        const auto hereOut = pointAt(directions[turn * rings + ring]);
                        const auto thereOut = pointAt(directions[next * rings + ring]);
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
