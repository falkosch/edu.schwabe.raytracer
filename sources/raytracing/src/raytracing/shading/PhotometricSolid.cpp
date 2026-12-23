#include "raytracing/shading/PhotometricSolid.h"
#include "../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // The steps around the axis and from pole to pole at which the least area is looked for
        constexpr ASizeT AreaSteps = 32;
    }

    PhotometricSolid PhotometricSolid::of(const PhotometricSolidKind kind, const Float4& halfSizes) noexcept
    {
        // once per light: the products of the two other half sizes for each axis (u: axis x v, axis: u x v, v: u x
        // axis)
        const auto others =
            zeroW(swizzle<1, 0, 0, 3>(halfSizes) * swizzle<2, 2, 1, 3>(halfSizes));
        const auto four = static_cast<Float>(4);
        // a flat face across an axis: a rectangle's 4 times, an ellipse's pi times that product
        const auto rectangles = others * Float4(four);
        const auto ellipses = others * Float4(Pi<Float>());
        // a cylinder's side seen across its axis: its length times the base's width there, 4 times the product
        const auto sides = rectangles * rectangles;
        PhotometricSolid solid{Zero<Float4>(), Zero<Float4>(), Zero<Float>(), Zero<Float>()};
        switch (kind)
        {
        case PhotometricSolidKind::Ellipsoid:
            solid.squares = ellipses * ellipses;
            break;
        case PhotometricSolidKind::Cylinder:
            solid.faces = blend<false, true, false, false>(Zero<Float4>(), ellipses);
            solid.squares = blend<false, true, false, false>(sides, Zero<Float4>());
            break;
        case PhotometricSolidKind::CylinderAlongLength:
            solid.faces = blend<true, false, false, false>(Zero<Float4>(), ellipses);
            solid.squares = blend<true, false, false, false>(sides, Zero<Float4>());
            break;
        case PhotometricSolidKind::CylinderAlongWidth:
            solid.faces = blend<false, false, true, false>(Zero<Float4>(), ellipses);
            solid.squares = blend<false, false, true, false>(sides, Zero<Float4>());
            break;
        default:
            solid.faces = rectangles;
            break;
        }
        solid.referenceArea = x1(solid.projectedAreas(Zero<Float8>(), One<Float8>(), Zero<Float8>()));
        // the least area: at directions all around, 8 heights at a time
        auto least = Float8(Infinity<Float>());
        const auto heights =
            (Float8(0, 1, 2, 3, 4, 5, 6, 7) + Half<Float8>()) * Float8(static_cast<Float>(0.125));
        const auto across = sqrt(One<Float8>() - heights * heights);
        for (auto step = Zero<ASizeT>(); step < AreaSteps; ++step)
        {
            // the areas are even in the direction: half a turn and the upper heights cover all
            const auto angle = Pi<Float>() * static_cast<Float>(step) / static_cast<Float>(AreaSteps);
            least = min(
                least,
                solid.projectedAreas(across * Float8(std::cos(angle)), heights, across * Float8(std::sin(angle)))
            );
            least = min(
                least,
                solid.projectedAreas(across * Float8(std::cos(angle)), -heights, across * Float8(std::sin(angle)))
            );
        }
        const auto least4 = min(lowerHalf(least), upperHalf(least));
        const auto least2 = min(least4, zwxy(least4));
        // and along the axes, where a box's is
        const auto alongAxes = min(
            min(
                solid.projectedAreas(One<Float8>(), Zero<Float8>(), Zero<Float8>()),
                solid.projectedAreas(Zero<Float8>(), Zero<Float8>(), One<Float8>())
            ),
            Float8(solid.referenceArea)
        );
        solid.leastArea = min(x(min(least2, yxwz(least2))), x1(alongAxes));
        return solid;
    }

    Float8 PhotometricSolid::projectedAreas(
        const Float8& alongU, const Float8& alongAxis, const Float8& alongV
    ) const noexcept
    {
        const auto flat = vectorization::abs(alongU) * Float8(x(faces)) + vectorization::abs(alongAxis) * Float8(y(faces))
            + vectorization::abs(alongV) * Float8(z(faces));
        const auto round = alongU * alongU * Float8(x(squares)) + alongAxis * alongAxis * Float8(y(squares))
            + alongV * alongV * Float8(z(squares));
        return flat + sqrt(round);
    }
}
