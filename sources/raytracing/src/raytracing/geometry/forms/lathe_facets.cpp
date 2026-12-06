#include "raytracing/geometry/forms/lathe_facets.h"
#include "../../../stdafx.h"

#include <cmath>

namespace raytracer
{
    std::vector<Facet> latheFacets(const Lathe& lathe, const ASizeT around)
    {
        // the directions across the axis at the steps, the first one again at the end
        std::vector<Float4> directions;
        for (auto step = Zero<ASizeT>(); step <= around; ++step)
        {
          const auto angle =
              Two<Float>() * Pi<Float>() * static_cast<Float>(step % around) / static_cast<Float>(around);
          directions.emplace_back(std::cos(angle), Zero<Float>(), std::sin(angle), Zero<Float>());
        }

        std::vector<Facet> facets;
        for (const auto& segment : lathe.getSegments())
        {
            const auto fromHeight = Float4(Zero<Float>(), y(segment.from), Zero<Float>(), One<Float>());
            const auto toHeight = Float4(Zero<Float>(), y(segment.to), Zero<Float>(), One<Float>());
            const auto pointAt = [](const Float4& height, const Float radius, const Float4& direction)
            {
                return multiplyAdd(direction, Float4(radius), height);
            };
            for (auto step = Zero<ASizeT>(); step < around; ++step)
            {
                const auto& first = directions[step];
                const auto& second = directions[step + 1];
                const auto a = pointAt(fromHeight, x(segment.from), first);
                const auto b = pointAt(fromHeight, x(segment.from), second);
                const auto c = pointAt(toHeight, x(segment.to), second);
                const auto d = pointAt(toHeight, x(segment.to), first);

                // outwards where the segment's normal points, between the two directions
                const auto across = first + second;
                const auto outwards =
                    multiplyAdd(across, Float4(x(segment.normal)), OneY<Float4>() * Float4(y(segment.normal)));
                const auto add = [&](const Float4& p, const Float4& q, const Float4& r)
                {
                    const auto normal = cross3(zeroW(q - p), zeroW(r - p));
                    if (!(length3(normal) > Zero<Float>()))
                    {
                        return;
                    }
                    if (dot3(normal, outwards) < Zero<Float>())
                    {
                        facets.emplace_back(p, r, q);
                    }
                    else
                    {
                        facets.emplace_back(p, q, r);
                    }
                };
                add(a, b, c);
                add(a, c, d);
            }
        }
        return facets;
    }
}
