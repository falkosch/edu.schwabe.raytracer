#include "raytracing/geometry/forms/quartic_curvature.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float quarticCurvature(const Float4& point, const Float hollowness) noexcept
    {
        // Of a surface f = 0 it is (|g|^2 tr H - g H g) / (2 |g|^3) with f's gradient g and second derivatives H
        // (Goldman 2005, "Curvature formulas for implicit curves and surfaces"), here per 4: g = p (p^2 - h), H
        // diagonal, 3 p^2 - h. Where the gradient is 0, the surface has no curvature: 0.
        const auto position = zeroW(point);
        const auto squares = position * position;
        const auto gradient = position * (squares - Float4(hollowness));
        const auto second = zeroW(Float4(static_cast<Float>(3)) * squares - Float4(hollowness));
        const auto squaredLength = dot3v(gradient, gradient);
        const auto trace = dot3v(second, One<Float4>());
        const auto along = dot3v(gradient * second, gradient);
        const auto curvature =
            Half<Float4>() * (squaredLength * trace - along) / (squaredLength * sqrt(squaredLength));
        return x(select(squaredLength > Epsilon<Float4>() * Epsilon<Float4>(), curvature, Zero<Float4>()));
    }
}
