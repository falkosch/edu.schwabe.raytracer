#include "raytracing/shading/brdf/VisibleNormalSampler.h"

#include "raytracing/shading/tangent_frame.h"

namespace raytracer::brdf
{
    using vectorization::abs;
    using vectorization::max;
    using vectorization::sqrt;

    VisibleNormalSampler::VisibleNormalSampler(const Float4& N, const Float4& V, const Float alpha) noexcept
    {
        frame = tangentFrame(N);

        // the view direction in the frame, stretched by alpha in the tangent plane
        alphaStretch = xy_zw(Float4(alpha), OneZ<Float4>());
        const auto Vh = normalize3((frame * V) * alphaStretch);

        // the frame around Vh: T1 = (-y, x, 0, 0) / length in the tangent plane, or x where Vh is the normal
        const auto VhSquared = sqr(Vh);
        const auto lengthSquared = xxxx(VhSquared) + yyyy(VhSquared);
        const auto perpendicular = yxwz(Vh) * (OneY<Float4>() - OneX<Float4>());
        const auto T1 = select(lengthSquared > Epsilon<Float4>(), perpendicular / sqrt(lengthSquared), OneX<Float4>());
        hemisphereFrame = MFloat4x4(T1, cross3(Vh, T1), Vh, Zero<Float4>());
    }

    Float4 VisibleNormalSampler::sample(const Float4& xi) const noexcept
    {
        const auto& Vh = hemisphereFrame.row2;

        // a point of the unit disk (r cos phi, r sin phi), its y warped towards the hemisphere's projection
        Float4 sinPhi, cosPhi;
        sincos(yyyy(xi) * (Two<Float4>() * Pi<Float4>()), sinPhi, cosPhi);
        const auto disk = sqrt(xxxx(xi)) * blend<false, true, false, false>(cosPhi, sinPhi);
        const auto s = multiplyAdd(zzzz(Vh), Half<Float4>(), Half<Float4>());
        const auto lower = sqrt(max(Zero<Float4>(), xxxx(negativeMultiplyAdd(disk, disk, One<Float4>()))));
        const auto warped = blend<false, true, false, false>(
            disk, multiplyAdd(s, disk, negativeMultiplyAdd(s, lower, lower)));

        // lifted onto the hemisphere: (t1, t2, sqrt(1 - t1^2 - t2^2), 0) in the frame around Vh
        const auto warpedSquared = sqr(warped);
        const auto lift = sqrt(max(Zero<Float4>(), One<Float4>() - (xxxx(warpedSquared) + yyyy(warpedSquared))));
        const auto Nh = blend<false, false, true, true>(warped, zeroW(lift)) * hemisphereFrame;

        // unstretched, clamped to the upper half, back out of the tangent frame (orthonormal: the length stays 1)
        const auto unstretched = Nh * alphaStretch;
        const auto Ht = normalize3(blend<false, false, true, false>(unstretched, max(unstretched, Zero<Float4>())));
        return Ht * frame;
    }

    Float3x8 VisibleNormalSampler::sample(const Float8& xiX, const Float8& xiY) const noexcept
    {
        // the point of the unit disk, its y warped towards the hemisphere's projection
        Float8 sinPhi, cosPhi;
        sincos(xiY * (Two<Float8>() * Pi<Float8>()), sinPhi, cosPhi);
        const auto radius = sqrt(xiX);
        const auto t1 = radius * cosPhi;
        const auto s = Float8(multiplyAdd(zzzz(hemisphereFrame.row2), Half<Float4>(), Half<Float4>()));
        const auto lower = sqrt(max(Zero<Float8>(), negativeMultiplyAdd(t1, t1, One<Float8>())));
        const auto t2 = multiplyAdd(s, radius * sinPhi, negativeMultiplyAdd(s, lower, lower));

        // lifted onto the hemisphere, in the frame around Vh
        const auto lift = sqrt(max(Zero<Float8>(), One<Float8>() - multiplyAdd(t1, t1, t2 * t2)));
        const auto Nh = Float3x8(t1, t2, lift) * hemisphereFrame;

        // unstretched, clamped to the upper half, back out of the tangent frame
        const auto alpha = Float8(xxxx(alphaStretch));
        const auto Ht = normalize(Float3x8(Nh.soaX * alpha, Nh.soaY * alpha, max(Nh.soaZ, Zero<Float8>())));
        return Ht * frame;
    }
}
