#include "raytracing/shading/EnvironmentPortal.h"
#include "../../stdafx.h"

namespace raytracer
{
    EnvironmentPortal::EnvironmentPortal(
        const Float4& center, const Float4& axisU, const Float4& axisV, const Float halfWidth, const Float halfHeight
    ) noexcept
        : center(center), axisU(axisU), axisV(axisV), normal(normalize3(cross3(axisU, axisV))), halfWidth(halfWidth),
          halfHeight(halfHeight)
    {
    }
}
