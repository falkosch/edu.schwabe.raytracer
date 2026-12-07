#include "raytracing/shading/ConvexEmitter.h"
#include "../../stdafx.h"

#include "raytracing/geometry/forms/CappedCone.h"
#include "raytracing/geometry/forms/Disc.h"
#include "raytracing/geometry/forms/QuarticSphere.h"
#include "raytracing/geometry/forms/RoundBox.h"
#include "raytracing/geometry/forms/RoundCone.h"
#include "raytracing/geometry/forms/RoundedCylinder.h"
#include "raytracing/geometry/forms/Sphere.h"

#include <cmath>
#include <numbers>

namespace raytracer
{
    namespace
    {
        // the smallest length divided by
        constexpr auto Tiny = static_cast<Float>(1e-12);

        // The scale of round outlines that gives their polygon their area
        [[nodiscard]] Float outlineScale() noexcept
        {
            static const auto scale = []
            {
                constexpr auto step = 2.0 * std::numbers::pi / static_cast<double>(ConvexEmitter::OutlineCorners);
                return static_cast<Float>(std::sqrt(step / std::sin(step)));
            }();
            return scale;
        }

        // The same for the quartic sphere's outlines in the mean of all directions: the square root of its surface,
        // 17.5872, per four times the polygons' mean area, 17.4178
        constexpr auto QuarticOutlineScale = static_cast<Float>(1.00485);

        // Both ends alike
        Float4 ends(const Float value) noexcept
        {
            return Float4(value, value, Zero<Float>(), Zero<Float>());
        }

        // The bottom's value and the top's
        Float4 ends(const Float bottom, const Float top) noexcept
        {
            return Float4(bottom, top, Zero<Float>(), Zero<Float>());
        }
    }

    std::optional<ConvexEmitter> ConvexEmitter::of(const Form& form) noexcept
    {
        const auto none = Zero<Float4>();
        if (dynamic_cast<const Sphere*>(&form))
        {
            return ConvexEmitter{none, none, ends(One<Float>()), none, false};
        }
        if (dynamic_cast<const QuarticSphere*>(&form))
        {
            return ConvexEmitter{none, none, ends(One<Float>()), none, false, true};
        }
        if (dynamic_cast<const Disc*>(&form))
        {
            return ConvexEmitter{ends(One<Float>()), none, none, none, true};
        }
        if (const auto* const cone = dynamic_cast<const CappedCone*>(&form))
        {
            return ConvexEmitter{
                ends(cone->geometry.bottomRadius, cone->geometry.topRadius), ends(NegativeOne<Float>(), One<Float>()),
                none, none, false
            };
        }
        if (const auto* const cone = dynamic_cast<const RoundCone*>(&form))
        {
            return ConvexEmitter{
                none, ends(x(cone->geometry.centers), y(cone->geometry.centers)),
                ends(cone->geometry.bottomRadius, cone->geometry.topRadius), none, false
            };
        }
        if (const auto* const cylinder = dynamic_cast<const RoundedCylinder*>(&form))
        {
            const auto height = One<Float>() - cylinder->geometry.rounding;
            return ConvexEmitter{
                ends(cylinder->geometry.radius - cylinder->geometry.rounding), ends(-height, height),
                ends(cylinder->geometry.rounding), none, false
            };
        }
        if (const auto* const box = dynamic_cast<const RoundBox*>(&form))
        {
            return ConvexEmitter{none, none, ends(box->geometry.radius), zeroW(box->geometry.core), false};
        }
        return std::nullopt;
    }

    Float4 ConvexEmitter::halfExtents() const noexcept
    {
        const auto across = max(x(circleRadii + ballRadii), y(circleRadii + ballRadii));
        const auto reaches = abs(heights) + ballRadii;
        const auto up = max(x(reaches), y(reaches));
        return core + Float4(across, up, across, Zero<Float>());
    }

    Float3x8 ConvexEmitter::supportPoints(const Float3x8& directions) const noexcept
    {
        if (quartic)
        {
            // where the normal (x^3, y^3, z^3) runs along the direction
            const Float3x8 roots(cbrt(directions.soaX), cbrt(directions.soaY), cbrt(directions.soaZ));
            const auto fourthRoot = sqrt(sqrt(dot(directions, roots)));
            return roots * (Float8(QuarticOutlineScale) / max(fourthRoot, Float8(Tiny)));
        }
        const auto scale = outlineScale();
        const auto acrossSquared =
            multiplyAdd(directions.soaX, directions.soaX, directions.soaZ * directions.soaZ);
        const auto across = sqrt(acrossSquared);
        const auto lengths = sqrt(multiplyAdd(directions.soaY, directions.soaY, acrossSquared));
        // the end that lies farther out
        const auto ahead = [&](const Float circleRadius, const Float height, const Float ballRadius)
        {
            return multiplyAdd(
                Float8(circleRadius), across, multiplyAdd(Float8(height), directions.soaY, Float8(ballRadius) * lengths)
            );
        };
        const auto top =
            ahead(y(circleRadii), y(heights), y(ballRadii)) > ahead(x(circleRadii), x(heights), x(ballRadii));
        const auto atEnd = [&top](const Float4& values) { return select(top, Float8(y(values)), Float8(x(values))); };
        // along the direction on the ball, along its part across the axis on the circle, to the corner of the core
        const auto balls = atEnd(ballRadii) * Float8(scale) / max(lengths, Float8(Tiny));
        const auto circles = multiplyAdd(atEnd(circleRadii), Float8(scale) / max(across, Float8(Tiny)), balls);
        const auto corner = [](const Float8& direction, const Float extent)
        {
            return select(direction >= Zero<Float8>(), Float8(extent), Float8(-extent));
        };
        return Float3x8(
            multiplyAdd(directions.soaX, circles, corner(directions.soaX, x(core))),
            multiplyAdd(directions.soaY, balls, atEnd(heights) + corner(directions.soaY, y(core))),
            multiplyAdd(directions.soaZ, circles, corner(directions.soaZ, z(core)))
        );
    }

    Float4 ConvexEmitter::toNearestCenter(const Float4& point) const noexcept
    {
        if (quartic)
        {
            const auto squared = zeroW(point * point);
            const auto height = vectorization::sqrt(dot3(squared, squared)) - One<Float>();
            return blend<false, false, false, true>(zeroW(-point * squared), Float4(height));
        }
        // from the core's nearest point; then in the plane of the point and the axis: across it and along it
        const auto fromCore = zeroW(point - clamp(point, -core, core));
        const auto acrossVector = blend<false, true, false, false>(fromCore, Zero<Float4>());
        const auto acrossLength = length3v(acrossVector);
        const auto outwards =
            select(acrossLength > Float4(Tiny), acrossVector / max(acrossLength, Float4(Tiny)), OneX<Float4>());
        const auto across = x(acrossLength);
        const auto up = y(fromCore);

        // The nearest centers on the bottom's disc, the top's and the side between the circles, one per lane: how far
        // across they lie, how far up, and their balls' radii. On the side a ball touches the surface beside its
        // center, leaning towards the end of the smaller balls.
        const auto sideAcross = y(circleRadii) - x(circleRadii);
        const auto sideUp = y(heights) - x(heights);
        const auto sideLength = std::sqrt(multiplyAdd(sideAcross, sideAcross, sideUp * sideUp));
        const auto perLength = One<Float>() / max(sideLength, Tiny);
        const auto fromBottomAcross = across - x(circleRadii);
        const auto fromBottomUp = up - x(heights);
        const auto along = (fromBottomAcross * sideAcross + fromBottomUp * sideUp) * perLength;
        const auto beside = (fromBottomAcross * sideUp - fromBottomUp * sideAcross) * perLength;
        const auto lean = (x(ballRadii) - y(ballRadii)) * perLength;
        const auto upright = std::sqrt(max(One<Float>() - lean * lean, static_cast<Float>(1e-6)));
        const auto share = clamp((along - beside * lean / upright) * perLength, Zero<Float>(), One<Float>());
        const auto onDiscs = clamp(Float4(across), Zero<Float4>(), circleRadii);
        const auto onSide = [share](const Float4& values) { return mix(xxxx(values), yyyy(values), share); };
        const auto centersAcross = blend<false, false, true, true>(onDiscs, onSide(circleRadii));
        const auto centersUp = blend<false, false, true, true>(heights, onSide(heights));
        const auto radii = blend<false, false, true, true>(ballRadii, onSide(ballRadii));

        const auto toCentersAcross = centersAcross - Float4(across);
        const auto toCentersUp = centersUp - Float4(up);
        const auto gaps =
            sqrt(multiplyAdd(toCentersAcross, toCentersAcross, toCentersUp * toCentersUp)) - radii;
        const auto nearest = argmin3(gaps);
        // between the discs and on the axis' side of the side
        const auto inside = fromBottomUp > Zero<Float>() && up < y(heights) && beside < Zero<Float>();
        const auto toCenter = multiplyAdd(outwards, Float4(toCentersAcross[nearest]),
                                          OneY<Float4>() * Float4(toCentersUp[nearest]));
        return blend<false, false, false, true>(
            zeroW(toCenter), Float4(inside ? NegativeOne<Float>() : gaps[nearest])
        );
    }
}
