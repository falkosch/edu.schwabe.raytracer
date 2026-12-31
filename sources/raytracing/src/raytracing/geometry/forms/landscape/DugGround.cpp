#include "raytracing/geometry/forms/landscape/DugGround.h"
#include "../../../../stdafx.h"

#include <limits>

namespace raytracer
{
    Float DugGround::lowest() const noexcept
    {
        auto least = Float4(std::numeric_limits<Float>::infinity());
        for (const auto& point : points)
        {
            least = min(least, point);
        }
        return y(least);
    }
}
