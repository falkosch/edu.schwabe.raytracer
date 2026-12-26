#include "raytracing/shading/LightParts.h"
#include "../../stdafx.h"

#include <vector>

namespace raytracer
{
    namespace
    {
        // How often the points are grouped anew (Lloyd's iteration)
        constexpr auto Rounds = 12;

        // From this length on, per the extents across it, a shape is a long one
        constexpr auto LongShare = static_cast<Float>(3);
    }

    LightParts LightParts::of(const std::span<const Float4> points, const std::span<const Float> areas)
    {
        LightParts parts;
        if (points.empty())
        {
            return parts;
        }
        const auto squaredDistances = [&parts](const Float4& point)
        {
            const auto apart = parts.centers - Float3x8(convert<Float3>(point));
            const auto counted = parts.shares > Zero<Float8>();
            return select(counted, dot(apart, apart), Float8(Infinity<Float>()));
        };
        const auto place = [&parts](const ASizeT lane, const Float4& point)
        {
            parts.centers.soaX[lane] = x(point);
            parts.centers.soaY[lane] = y(point);
            parts.centers.soaZ[lane] = z(point);
        };
        // to begin with, each part as far from the others as there are points
        place(Zero<ASizeT>(), points.front());
        parts.shares[Zero<ASizeT>()] = One<Float>();
        parts.count = One<ASizeT>();
        while (parts.count < Float8::SIZE)
        {
            auto farthest = Zero<Float>();
            auto at = Zero<ASizeT>();
            for (auto index = Zero<ASizeT>(); index < points.size(); ++index)
            {
                const auto nearest = vectorization::min(squaredDistances(points[index]));
                if (nearest > farthest)
                {
                    farthest = nearest;
                    at = index;
                }
            }
            if (!(farthest > Zero<Float>()))
            {
                break;
            }
            place(parts.count, points[at]);
            parts.shares[parts.count] = One<Float>();
            ++parts.count;
        }
        // each part in the middle of the points nearest to it
        for (auto round = 0; round < Rounds; ++round)
        {
            Float4 sums[Float8::SIZE];
            Float squares[Float8::SIZE]{};
            Float weights[Float8::SIZE]{};
            auto whole = Zero<Float>();
            for (auto index = Zero<ASizeT>(); index < points.size(); ++index)
            {
                const auto lane = argmin(squaredDistances(points[index]));
                sums[lane] += zeroW(points[index]) * Float4(areas[index]);
                squares[lane] += dot3(points[index], points[index]) * areas[index];
                weights[lane] += areas[index];
                whole += areas[index];
            }
            for (auto lane = Zero<ASizeT>(); lane < parts.count; ++lane)
            {
                const auto isUsed = weights[lane] > Zero<Float>();
                parts.shares[lane] = isUsed ? weights[lane] / whole : Zero<Float>();
                if (isUsed)
                {
                    const auto middle = sums[lane] / Float4(weights[lane]);
                    place(lane, middle);
                    parts.sizesSquared[lane] =
                        max(squares[lane] / weights[lane] - dot3(middle, middle), Zero<Float>());
                }
            }
        }
        return parts;
    }

    LightParts LightParts::along(const Float4& first, const Float4& second, const Float4& third) noexcept
    {
        LightParts parts;
        const auto squares = Float4(dot3(first, first), dot3(second, second), dot3(third, third), Zero<Float>());
        const auto longest = argmax(squares);
        const auto longestSquared = squares[longest];
        const auto acrossSquared = horizontalSum(squares) - longestSquared;
        if (!(longestSquared > sqr(LongShare) * acrossSquared))
        {
            return parts;
        }
        const Float4 sides[] = {first, second, third};
        parts.count = Float8::SIZE;
        // the middles of eighths from one end to the other
        const auto places = (Float8(
            static_cast<Float>(0), static_cast<Float>(1), static_cast<Float>(2), static_cast<Float>(3),
            static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
        ) + Half<Float8>()) * Float8(static_cast<Float>(0.25)) - One<Float8>();
        parts.centers = Float3x8(convert<Float3>(sides[longest])) * places;
        parts.shares = Float8(static_cast<Float>(0.125));
        // (an eighth of the line: a twelfth of its squared length)
        parts.sizesSquared =
            Float8(Half<Float>() * acrossSquared + longestSquared * static_cast<Float>(1.0 / 192.0));
        return parts;
    }
}
