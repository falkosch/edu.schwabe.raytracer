#include "raytracing/geometry/forms/landscape/PitProfile.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // In units of the plate's radius, along the fall: the pit's middle and half its width, from the plate's far
        // edge to the line that it turned about, and the mound's around where the plate stands. Across the fall both
        // are as wide as the plate
        constexpr auto PitMiddle = static_cast<Float>(-0.25);
        constexpr auto PitHalf = static_cast<Float>(0.75);
        constexpr auto MoundMiddle = static_cast<Float>(0.85);
        constexpr auto MoundHalf = static_cast<Float>(0.5);

        // The circle around both
        constexpr auto CircleMiddle = static_cast<Float>(0.17);
        constexpr auto CircleReach = static_cast<Float>(1.28);

        // The share of what crumbles off the plate that ends up in the pit again
        constexpr auto FallsBack = static_cast<Float>(0.5);
    }

    PitProfile::PitProfile(const GroundPit& pit) noexcept
        : foot(pit.foot), radius(pit.radius), crumbled(clamp(pit.crumbled, Zero<Float>(), One<Float>())),
          depth(pit.depth * (One<Float>() - FallsBack * crumbled)),
          // half an ellipsoid's volume (2/3 pi a b c) for the pit as it was torn, a paraboloid's (1/2 pi a b c) for
          // the mound
          height(pit.depth * (One<Float>() - FallsBack) * crumbled
              * static_cast<Float>(4.0 / 3.0) * PitHalf / MoundHalf),
          covered(One<Float>() - clamp(pit.bare, Zero<Float>(), One<Float>()))
    {
        const auto angle = pit.direction * Pi<Float>() / static_cast<Float>(180);
        way = Float2(vectorization::cos(angle), vectorization::sin(angle));
    }

    void PitProfile::shares(const Float8& xs, const Float8& zs, Float8& pitOut, Float8& moundOut) const noexcept
    {
        const auto perRadius = Float8(One<Float>() / radius);
        const auto offsetX = (xs - Float8(x(foot))) * perRadius;
        const auto offsetZ = (zs - Float8(y(foot))) * perRadius;
        const auto along = offsetX * Float8(x(way)) + offsetZ * Float8(y(way));
        const auto across = offsetZ * Float8(x(way)) - offsetX * Float8(y(way));
        const auto inside = [&](const Float middle, const Float half)
        {
            const auto off = (along - Float8(middle)) * Float8(One<Float>() / half);
            return max(One<Float8>() - off * off - across * across, Zero<Float8>());
        };
        // its torn walls slump as it fills
        const auto pit = inside(PitMiddle, PitHalf);
        pitOut = mix(sqrt(pit), pit, Float8(crumbled));
        moundOut = inside(MoundMiddle, MoundHalf);
    }

    Float8 PitProfile::shift(const Float8& xs, const Float8& zs) const noexcept
    {
        Float8 pit;
        Float8 mound;
        shares(xs, zs, pit, mound);
        return mound * Float8(height) - pit * Float8(depth);
    }

    Float8::VectorBoolType PitProfile::bare(const Float8& xs, const Float8& zs) const noexcept
    {
        Float8 pit;
        Float8 mound;
        shares(xs, zs, pit, mound);
        const auto raised = height > Zero<Float>() ? mound : Zero<Float8>();
        return max(pit, raised) > Float8(covered);
    }

    Float2 PitProfile::getMiddle() const noexcept
    {
        return foot + way * Float2(CircleMiddle * radius);
    }

    Float PitProfile::getReach() const noexcept
    {
        return CircleReach * radius;
    }
}
