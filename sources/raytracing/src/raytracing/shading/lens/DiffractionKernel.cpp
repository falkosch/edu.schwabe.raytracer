#include "raytracing/shading/lens/DiffractionKernel.h"
#include "../../../stdafx.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // The rays' steps per pixel
        constexpr int StepsPerPixel = 4;

        // The perimeter of the opening of the radius 1
        [[nodiscard]] Float perimeterOf(const shading::ApertureShape& aperture) noexcept
        {
            if (aperture.isRound())
            {
                return Two<Float>() * Pi<Float>();
            }
            const auto& corners = aperture.corners();
            return static_cast<Float>(aperture.blades()) * length3(corners[1] - corners[0]);
        }
    }

    DiffractionKernel::DiffractionKernel(
        const shading::ApertureShape& aperture, const Float8& phases, const ASizeT reachIn
    )
        : reach(reachIn), rows(reachIn + reachIn + One<ASizeT>()), leaving(Zero<Float8>())
    {
        const auto shares = strengths(aperture, phases);
        if (reach == Zero<ASizeT>())
        {
            return;
        }
        if (aperture.isRound())
        {
            addRound(shares);
        }
        else
        {
            addRays(aperture, shares);
        }
        // (rounding must not take more than there is)
        leaving = Zero<Float8>();
        for (const auto& row : rows)
        {
            for (const auto& weight : row.weights)
            {
                leaving += weight;
            }
        }
        assert(allTrue(leaving <= One<Float8>() + Float8(static_cast<Float>(1e-3))));
    }

    Float8 DiffractionKernel::strengths(const shading::ApertureShape& aperture, const Float8& phases) noexcept
    {
        return min(Float8(perimeterOf(aperture) / (Pi<Float>() * aperture.area())) / phases, One<Float8>());
    }

    ASizeT DiffractionKernel::rayCount(const shading::ApertureShape& aperture) noexcept
    {
        const auto blades = static_cast<ASizeT>(aperture.blades());
        return aperture.isRound() ? Zero<ASizeT>() : blades % Two<ASizeT>() == Zero<ASizeT>() ? blades : blades + blades;
    }

    ASizeT DiffractionKernel::getReach() const noexcept
    {
        return reach;
    }

    const DiffractionKernel::Row& DiffractionKernel::row(const int up) const noexcept
    {
        return rows[static_cast<ASizeT>(up + static_cast<int>(reach))];
    }

    Float8 DiffractionKernel::scattered() const noexcept
    {
        return leaving;
    }

    // Evenly all around: the share beyond r is s / r from r = s on (all of it there), so per area s / (2 pi r^3).
    // Each pixel its mean over points of it, more of them near the middle, where it is steep
    void DiffractionKernel::addRound(const Float8& shares)
    {
        const auto last = static_cast<int>(reach);
        const auto farthest = static_cast<Float>(reach) + Half<Float>();
        const auto perArea = shares / Float8(Two<Float>() * Pi<Float>());
        for (auto up = -last; up <= last; ++up)
        {
            for (auto column = -last; column <= last; ++column)
            {
                const auto middle =
                    std::hypot(static_cast<Float>(column), static_cast<Float>(up));
                if ((column == 0 && up == 0) || middle > farthest)
                {
                    continue;
                }
                const auto points = middle < static_cast<Float>(4) ? 8 : middle < static_cast<Float>(16) ? 2 : 1;
                const auto apart = One<Float>() / static_cast<Float>(points);
                auto sum = Zero<Float8>();
                for (auto j = 0; j < points; ++j)
                {
                    const auto y = static_cast<Float>(up) + (static_cast<Float>(j) + Half<Float>()) * apart
                        - Half<Float>();
                    for (auto i = 0; i < points; ++i)
                    {
                        const auto x = static_cast<Float>(column) + (static_cast<Float>(i) + Half<Float>()) * apart
                            - Half<Float>();
                        const auto square = x * x + y * y;
                        const auto distance = Float8(vectorization::sqrt(square));
                        sum += select(distance > shares, perArea / (distance * Float8(square)), Zero<Float8>());
                    }
                }
                add(column, up, sum * Float8(apart * apart));
            }
        }
    }

    // Each edge's ray to both sides along its normal: of the share s an edge has its length per the perimeter, half
    // to each side, so beyond r on one side that half per r. In steps along the ray, each step's light to the four
    // pixels around its middle
    void DiffractionKernel::addRays(const shading::ApertureShape& aperture, const Float8& shares)
    {
        const auto& corners = aperture.corners();
        const auto blades = static_cast<ASizeT>(aperture.blades());
        const auto perSide = shares * Float8(Half<Float>() / static_cast<Float>(blades));
        const auto farthest = static_cast<Float>(reach);
        const auto steps = static_cast<int>(reach) * StepsPerPixel;
        constexpr auto Step = static_cast<Float>(1.0 / StepsPerPixel);
        for (auto edge = Zero<ASizeT>(); edge < blades; ++edge)
        {
            // (a regular polygon: the normal points from the middle to the edge's)
            const auto outward = normalize3(corners[edge] + corners[edge + One<ASizeT>()]);
            for (const auto side : {One<Float>(), NegativeOne<Float>()})
            {
                const auto alongX = x(outward) * side;
                const auto alongY = y(outward) * side;
                for (auto step = 0; step < steps; ++step)
                {
                    const auto from = static_cast<Float>(step) * Step;
                    const auto to = std::min(from + Step, farthest);
                    // (all of the share lies beyond r = s)
                    const auto light =
                        perSide * (One<Float8>() / max(Float8(from), shares) - One<Float8>() / max(Float8(to), shares));
                    const auto middle = Half<Float>() * (from + to);
                    const auto px = middle * alongX;
                    const auto py = middle * alongY;
                    const auto column = std::floor(px);
                    const auto up = std::floor(py);
                    const auto right = px - column;
                    const auto above = py - up;
                    const auto c = static_cast<int>(column);
                    const auto r = static_cast<int>(up);
                    add(c, r, light * Float8((One<Float>() - right) * (One<Float>() - above)));
                    add(c + 1, r, light * Float8(right * (One<Float>() - above)));
                    add(c, r + 1, light * Float8((One<Float>() - right) * above));
                    add(c + 1, r + 1, light * Float8(right * above));
                }
            }
        }
    }

    void DiffractionKernel::add(const int column, const int up, const Float8& weight)
    {
        const auto last = static_cast<int>(reach);
        // (the middle pixel keeps its own, and what would go beyond the reach)
        if ((column == 0 && up == 0) || std::abs(column) > last || std::abs(up) > last
            || !anyTrue(weight > Zero<Float8>()))
        {
            return;
        }
        auto& row = rows[static_cast<ASizeT>(up + last)];
        // a ray's steps come one after the other: the pixel is among the last ones, or new
        const auto count = row.columns.size();
        for (auto back = Zero<ASizeT>(); back < std::min<ASizeT>(count, 4 * StepsPerPixel); ++back)
        {
            if (const auto index = count - One<ASizeT>() - back; row.columns[index] == column)
            {
                row.weights[index] += weight;
                return;
            }
        }
        row.columns.push_back(column);
        row.weights.push_back(weight);
    }
}
