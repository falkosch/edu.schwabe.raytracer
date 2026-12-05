#include "scenemodel/spot_angles.h"
#include "../stdafx.h"

#include <algorithm>
#include <utility>

namespace scenemodel
{
    namespace
    {
        // A bound that doesn't bind, and the steepest slope of a beam that counts (the rest is the shutter's plane)
        constexpr auto Unbounded = static_cast<Float>(1e9);
        constexpr auto MaxSlope = static_cast<Float>(1e4);

        // The least cosine between the plane's sides and a direction across it, and the least magnitude of a lens's
        // scale
        constexpr auto MinCosine = static_cast<Float>(1e-6);

        // What bounds the light, and the number of the bounds
        enum Source : ASizeT
        {
            Shutter,
            BarnDoors,
            EmitterNegative,
            EmitterPositive,
            Sources
        };
        static_assert(Sources == Float4::SIZE);

        // Bounds of the positions on the shutter that light passes for an outgoing direction of the slope m, each the
        // line offset + slope * m: one per source, the shutter, the barn doors and the emitter's two ends
        struct Bounds
        {
            alignas(XMM_ALIGNMENT) Float offsets[Sources];
            alignas(XMM_ALIGNMENT) Float slopes[Sources]{};

            explicit Bounds(const Float unbounded) noexcept : offsets{unbounded, unbounded, unbounded, unbounded}
            {
            }

            void set(const ASizeT source, const Float offset, const Float slope) noexcept
            {
                offsets[source] = offset;
                slopes[source] = slope;
            }
        };

        // The slopes m where the 4 lines offset + slope * m aren't negative, within the interval (x, y: empty where x >
        // y)
        Float4 whereNotNegative(const Float4& offsets, const Float4& slopes, const Float4& interval) noexcept
        {
            const auto rising = slopes > Zero<Float4>();
            const auto falling = slopes < Zero<Float4>();
            const auto zeros = -offsets / select(rising | falling, slopes, One<Float4>());
            const auto least = max(select(rising, zeros, Float4(-Unbounded)));
            const auto most = min(select(falling, zeros, Float4(Unbounded)));
            // a constant line below 0: nowhere
            const auto nowhere = anyTrue(~(rising | falling) & (offsets < Float4(-MinCosine)));
            return Float4(
                nowhere ? Unbounded : std::max(x(interval), least), std::min(y(interval), most), Zero<Float>(),
                Zero<Float>()
            );
        }
    }

    std::optional<SpotAngles> spotAngles(const raytracer::SpotLightGeometry& spot, const ASizeT side) noexcept
    {
        if (!(spot.length > Zero<Float>()))
        {
            return std::nullopt;
        }
        // The plane of the axis and the side: the direction along the shutter in it, and the shutter's normal's part in
        // it, whose cosine to the normal is the share of the normal
        const auto& along = side == Zero<ASizeT>() ? spot.tangentU : spot.tangentV;
        const auto shutterU = spot.shutterTangentU();
        const auto shutterV = spot.shutterTangentV();
        const auto shutterNormal = spot.shutterNormal();
        const auto sideNormal = dot3v(shutterNormal, along);
        const auto axisNormal = dot3v(shutterNormal, spot.axis);
        const auto across = normalize3(along * axisNormal - spot.axis * sideNormal);
        const auto normal = normalize3(along * sideNormal + spot.axis * axisNormal);
        const auto share = dot3(normal, shutterNormal);
        const auto power = spot.lensPower * share;

        // The shutter's extent: where the direction leaves its outline
        const auto disc = spot.shutterShape == raytracer::SpotShape::Disc;
        const auto acrossSides = Float4(dot3(across, shutterU), dot3(across, shutterV), One<Float>(), One<Float>());
        const auto reaches = blend<false, false, true, true>(
            spot.shutterHalfSize / max(abs(acrossSides), Float4(MinCosine)), Float4(Unbounded)
        );
        const auto shutterHalf = disc ? x(spot.shutterHalfSize) : min(reaches);
        if (!(shutterHalf > Zero<Float>()))
        {
            return std::nullopt;
        }

        // The light that leaves the shutter at the position s along it with the slope m against the normal (m across +
        // normal) is there for s between the lower and the upper bounds.
        auto lower = Bounds(-Unbounded);
        auto upper = Bounds(Unbounded);
        lower.set(Shutter, -shutterHalf, Zero<Float>());
        upper.set(Shutter, shutterHalf, Zero<Float>());
        if (spot.hasBarnDoors())
        {
            // at the opening's distance it is at s + m reach, reach = distance / share along the normal: within the
            // half sizes along both of the opening's sides
            const auto reach = spot.barnDoorDistance / share;
            const auto offsets =
                Float4(dot3(normal, shutterU), dot3(normal, shutterV), Zero<Float>(), Zero<Float>()) * Float4(reach);
            const auto parallel = abs(acrossSides) < Float4(MinCosine);
            const auto divisors = select(parallel, One<Float4>(), acrossSides);
            const auto first = (-spot.barnDoorHalfSize - offsets) / divisors;
            const auto second = (spot.barnDoorHalfSize - offsets) / divisors;
            const auto unused = blend<false, false, true, true>(parallel, Zero<Float4>() <= Zero<Float4>());
            if (const auto missed = parallel & (abs(offsets) > spot.barnDoorHalfSize);
                anyTrue(blend<false, false, true, true>(missed, Zero<Float4>() > Zero<Float4>())))
            {
                return std::nullopt;
            }
            lower.set(BarnDoors, max(select(unused, Float4(-Unbounded), min(first, second))), -reach);
            upper.set(BarnDoors, min(select(unused, Float4(Unbounded), max(first, second))), -reach);
        }
        // Traced back into the hull, bent by the lens, it is at s (1 - power d) - m d at the depth d below the shutter:
        // above the emitter's end on the other side, below its end on the side, each at its position and depth
        const auto emitterHalf = spot.emitterShape == raytracer::SpotShape::Disc || side == Zero<ASizeT>()
                                     ? x(spot.emitterHalfSize)
                                     : y(spot.emitterHalfSize);
        for (const auto positive : {false, true})
        {
            const auto end = spot.emitterOffset() + along * (positive ? emitterHalf : -emitterHalf);
            const auto position = dot3(end, across);
            const auto depth = -dot3(end, normal);
            const auto scale = One<Float>() - power * depth;
            const auto magnitude = std::max(vectorization::abs(scale), MinCosine);
            const auto divisor = scale < Zero<Float>() ? -magnitude : magnitude;
            // a negative scale (beyond the lens's focus) turns the bound around
            (positive == (divisor > Zero<Float>()) ? upper : lower)
                .set(positive ? EmitterPositive : EmitterNegative, position / divisor, depth / divisor);
        }

        // The field: every lower bound below every upper one
        const auto lowerOffsets = Float4(lower.offsets);
        const auto lowerSlopes = Float4(lower.slopes);
        const auto upperOffsets = Float4(upper.offsets);
        const auto upperSlopes = Float4(upper.slopes);
        auto field = Float4(-MaxSlope, MaxSlope, Zero<Float>(), Zero<Float>());
        for (auto source = Zero<ASizeT>(); source < Sources; ++source)
        {
            field = whereNotNegative(
                Float4(upper.offsets[source]) - lowerOffsets, Float4(upper.slopes[source]) - lowerSlopes, field
            );
        }
        if (!(x(field) < y(field)))
        {
            return std::nullopt;
        }

        // The even light: where both bounds of one source are the closest ones, the longest of them
        auto even = Zero<Float4>();
        const auto emitterLower = lower.offsets[EmitterNegative] > -Unbounded ? EmitterNegative : EmitterPositive;
        const auto emitterUpper = upper.offsets[EmitterPositive] < Unbounded ? EmitterPositive : EmitterNegative;
        for (const auto& [below, above] :
             {std::pair{Shutter, Shutter}, std::pair{BarnDoors, BarnDoors}, std::pair{emitterLower, emitterUpper}})
        {
            if (!(lower.offsets[below] > -Unbounded) || !(upper.offsets[above] < Unbounded))
            {
                continue;
            }
            auto closest = whereNotNegative(
                Float4(lower.offsets[below]) - lowerOffsets, Float4(lower.slopes[below]) - lowerSlopes, field
            );
            closest = whereNotNegative(
                upperOffsets - Float4(upper.offsets[above]), upperSlopes - Float4(upper.slopes[above]), closest
            );
            even = select(y(closest) - x(closest) > y(even) - x(even), closest, even);
        }

        // the slopes as angles from the axis
        const auto degrees = [&](const Float4& slopes)
        {
            const auto towardsSide = multiplyAdd(slopes, dot3v(across, along), dot3v(normal, along));
            const auto towardsAxis = multiplyAdd(slopes, dot3v(across, spot.axis), dot3v(normal, spot.axis));
            const auto angles = atan2(towardsAxis, towardsSide) * Float4(static_cast<Float>(180) / Pi<Float>());
            return convert<Float2>(angles);
        };
        auto angles = SpotAngles{degrees(field), std::nullopt};
        if (y(even) > x(even))
        {
            angles.even = degrees(even);
        }
        return angles;
    }
}
