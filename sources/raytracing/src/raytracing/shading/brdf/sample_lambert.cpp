#include "raytracing/shading/brdf/sample_lambert.h"

#include "raytracing/shading/tangent_frame.h"

namespace raytracer::brdf
{
    Float4 sampleLambert(const Float4& N, const Float4& xi) noexcept
    {
        // the tangent frame around N as the rows of a matrix: v * frame takes v out of it
        const auto frame = tangentFrame(N);

        // the concentric mapping: the square [-1, 1]^2 to the unit disk, its square rings to circles. The coordinate
        // of the larger magnitude is the radius, the other one's ratio to it turns the angle within its quarter.
        const auto square = multiplyAdd(xi, Two<Float4>(), NegativeOne<Float4>());
        const auto a = xxxx(square);
        const auto b = yyyy(square);
        const auto aWider = abs(a) > abs(b);
        const auto radius = select(aWider, a, b);
        const auto quarterPi = Half<Float4>() * Half<Float4>() * Pi<Float4>();
        // the center (a = b = 0) has the radius 0 and any angle
        const auto ratio = select(aWider, b, a) / select(radius == Zero<Float4>(), One<Float4>(), radius);
        const auto halfPi = quarterPi + quarterPi;
        const auto phi = select(aWider, quarterPi * ratio, negativeMultiplyAdd(quarterPi, ratio, halfPi));
        Float4 sinPhi, cosPhi;
        sincos(phi, sinPhi, cosPhi);
        const auto disk = radius * blend<false, true, false, false>(cosPhi, sinPhi);

        // lifted onto the hemisphere: (x, y, sqrt(1 - r^2), 0) in the frame around N
        const auto lift = sqrt(max(Zero<Float4>(), One<Float4>() - sqr(radius)));
        return blend<false, false, true, true>(disk, zeroW(lift)) * frame;
    }

    Float3x8 sampleLambert(const Float4& N, const Float8& xiX, const Float8& xiY) noexcept
    {
        // the concentric mapping, as for one sample
        const auto a = multiplyAdd(xiX, Two<Float8>(), NegativeOne<Float8>());
        const auto b = multiplyAdd(xiY, Two<Float8>(), NegativeOne<Float8>());
        const auto aWider = abs(a) > abs(b);
        const auto radius = select(aWider, a, b);
        const auto quarterPi = Half<Float8>() * Half<Float8>() * Pi<Float8>();
        const auto ratio = select(aWider, b, a) / select(radius == Zero<Float8>(), One<Float8>(), radius);
        const auto halfPi = quarterPi + quarterPi;
        const auto phi = select(aWider, quarterPi * ratio, negativeMultiplyAdd(quarterPi, ratio, halfPi));
        Float8 sinPhi, cosPhi;
        sincos(phi, sinPhi, cosPhi);

        // lifted onto the hemisphere, in the frame around N
        const auto lift = sqrt(max(Zero<Float8>(), negativeMultiplyAdd(radius, radius, One<Float8>())));
        return Float3x8(radius * cosPhi, radius * sinPhi, lift) * tangentFrame(N);
    }
}
