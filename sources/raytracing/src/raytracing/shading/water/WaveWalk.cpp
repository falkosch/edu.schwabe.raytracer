#include "raytracing/shading/water/WaveWalk.h"
#include "../../../stdafx.h"

#include <algorithm>

namespace raytracer
{
    namespace
    {
        // Waves show by their height where they are this many times as long as a ray is wide, or more: those that are
        // shorter are less high than a tenth of the width
        constexpr auto Coarser = static_cast<Float>(8);

        // What a ray without a width sees by the large waves alone, per the highest ones' length: how closely it finds
        // them. (All waves took a sea's shadow rays 35000 cycles each, twenty times the rest of its render)
        constexpr auto LargeWidth = static_cast<Float>(0.04);
        // From this width on, per that length, the waves are gone for a ray
        constexpr auto StillWidth = static_cast<Float>(0.5);

        // The steepest slope that a step reckons with, per the root of the mean square of the slopes: a steeper one is
        // rare, and a step may miss the tip of its crest
        constexpr auto Steepest = static_cast<Float>(3);

        // A ray that grazes a crest would creep along: a step's least length per the highest waves' length, and by how
        // much it grows from step to step
        constexpr auto LeastStep = static_cast<Float>(2e-4);
        constexpr auto Growing = static_cast<Float>(1.07);
        // and those of one that looks for the large waves
        constexpr auto LargeStep = static_cast<Float>(0.05);
        constexpr auto LargeGrowing = static_cast<Float>(1.3);
        constexpr auto MaxSteps = 96;

        // Far over the water a ray takes the waves of a width as wide as this many gaps alone, and those of a quarter
        // of it if they come nearer than a share of it: the shorter ones reach out of them by a smaller share (four
        // times their heights' deviation, 0.07 over the number from which on they are missing: Elfouhaily's short
        // waves)
        constexpr auto Farther = static_cast<Float>(1.5);
        constexpr auto Closer = static_cast<Float>(0.25);
        constexpr auto Near = static_cast<Float>(0.25);
        constexpr auto Others = static_cast<Float>(0.12);
        // and the first look at where a steep ray meets it, per the highest waves' length
        constexpr auto FirstLook = static_cast<Float>(0.1);
        constexpr auto MaxClosingSteps = 4;

        [[nodiscard]] Float4 levelPart(const Float4& vector) noexcept
        {
            return blend<false, true, false, true>(vector, Zero<Float4>());
        }
    }

    WaveWalk::WaveWalk(
        const WaterWaves& wavesIn, const Ray& ray, const Float widthIn, const Float spreadIn, const Float seenBy
    ) noexcept
        : waves(wavesIn), origin(ray.origin), direction(zeroW(ray.direction)), width(widthIn), spread(spreadIn),
          large(widthIn == Zero<Float>() && spreadIn == Zero<Float>()),
          seenByLarge(LargeWidth * wavesIn.highestLength()),
          still(large && Coarser * seenBy > StillWidth * wavesIn.highestLength()),
          across(length3(levelPart(ray.direction))), sway(Zero<Float4>())
    {
    }

    Float WaveWalk::widthAt(const Float distance) const noexcept
    {
        return large ? seenByLarge : Coarser * vectorization::abs(width + spread * distance);
    }

    Float WaveWalk::steepestOf(const Float seen) const noexcept
    {
        return Steepest * vectorization::sqrt(large ? waves.largeSlopes() : waves.shownSlopes(seen));
    }

    WaveWalk::Gap WaveWalk::gapAt(const Float distance, const Float seen) noexcept
    {
        const auto place = origin + direction * Float4(distance);
        if (still)
        {
            return {y(place), Zero<Float4>()};
        }
        if (!swayKnown)
        {
            sway = levelPart(place - (large ? waves.largeRestOf(place) : waves.restOf(place, seen)));
            swayKnown = true;
        }
        const auto rest = place - sway;
        const auto motion = large ? waves.largeMotionOf(rest) : waves.motionOf(rest, seen);
        sway = levelPart(motion.shift);
        // the water there is beside the ray by a little: its slope leads to it
        const auto beside = levelPart(rest + motion.shift - place);
        return {y(place) - y(motion.shift) + dot3(motion.slopes, beside), motion.slopes};
    }

    bool WaveWalk::isAbove(const Float distance) noexcept
    {
        // a branch: most rays start far above
        const auto height = y(origin) + y(direction) * distance;
        const auto highest = waves.highest();
        return height > highest || (height > -highest && gapAt(distance, widthAt(distance)).height > Zero<Float>());
    }

    Float4 WaveWalk::slopesAt(const Float distance) noexcept
    {
        return gapAt(distance, widthAt(distance)).slopes;
    }

    WaveCrossing WaveWalk::closing(
        Float from, Float gapFrom, Float to, Gap gapTo, const Float side
    ) noexcept
    {
        const auto enough = static_cast<Float>(0.01) * widthAt(to);
        for (auto step = 0; step < MaxClosingSteps && !(vectorization::abs(gapTo.height) < enough); ++step)
        {
            // Newton's step from the end, or else the chord's
            const auto closes = side * (y(direction) - dot3(gapTo.slopes, direction));
            auto next = to - side * gapTo.height / closes;
            if (!(next > from && next < to))
            {
                next = from + (to - from) * clamp(
                    gapFrom / (gapFrom - side * gapTo.height), static_cast<Float>(0.05), static_cast<Float>(0.95)
                );
            }
            const auto there = gapAt(next, widthAt(next));
            if (side * there.height > Zero<Float>())
            {
                // (the end stays: a last step lands between the two)
                from = next;
                gapFrom = side * there.height;
                if (gapFrom < enough)
                {
                    return {next, there.slopes};
                }
                continue;
            }
            to = next;
            gapTo = there;
        }
        return {to, gapTo.slopes};
    }

    std::optional<WaveCrossing>
    WaveWalk::next(Float from, const Float to, const bool above, const bool fromSurface) noexcept
    {
        const auto side = above ? One<Float>() : NegativeOne<Float>();
        const auto rising = y(direction);
        const auto highest = still ? Zero<Float>() : waves.highest();
        // to where the highest waves reach, from this side
        const auto height = side * (y(origin) + rising * from);
        const auto sinking = -side * rising;
        if (height > highest)
        {
            if (!(sinking > Zero<Float>()))
            {
                return {};
            }
            from += (height - highest) / sinking;
        }
        const auto steepest = steepestOf(widthAt(from));
        // how fast the gap may close
        const auto rate = steepest * across + sinking;
        if (!(from < to) || !(rate > Zero<Float>()))
        {
            return {};
        }
        // a ray that is steeper than the waves goes through them once: from where it would meet the still water
        if (sinking > steepest * across)
        {
            const auto level = -y(origin) / rising;
            auto distance = max(level, from);
            if (large)
            {
                // Through the still water: where the waves are a little higher or lower shows in no shadow and no
                // diffuse light, and a pool's floor sends most of its rays up so (their sums took a fifth of its
                // render)
                return distance < to ? std::optional(WaveCrossing{distance, Zero<Float4>()}) : std::nullopt;
            }
            // (the first look by the large waves)
            auto gap = gapAt(distance, max(widthAt(distance), FirstLook * waves.highestLength()));
            for (auto step = 0; step < MaxClosingSteps; ++step)
            {
                const auto closes = min(
                    rising * side - side * dot3(gap.slopes, direction), static_cast<Float>(-0.1) * sinking
                );
                const auto closer = side * gap.height / closes;
                distance = max(distance - closer, from);
                const auto seen = widthAt(distance);
                if (step > 0 && vectorization::abs(gap.height) < static_cast<Float>(0.02) * seen)
                {
                    break;
                }
                gap = gapAt(distance, seen);
            }
            return distance < to ? std::optional(WaveCrossing{distance, gap.slopes}) : std::nullopt;
        }

        auto before = from;
        auto gapBefore = fromSurface ? Zero<Float>() : highest;
        // whether it has been on its side since it started
        auto leaves = fromSurface;
        auto shortest = (large ? LargeStep : LeastStep) * waves.highestLength();
        const auto growing = large ? LargeGrowing : Growing;
        for (auto step = 0; step < MaxSteps; ++step)
        {
            // high over the water it takes the longer waves alone, as the others don't reach it
            const auto seen = widthAt(from);
            auto taken = large ? seen : max(seen, Farther * gapBefore);
            auto gap = gapAt(from, taken);
            while (taken > seen && side * gap.height < Near * taken)
            {
                taken = max(seen, Closer * taken);
                gap = gapAt(from, taken);
            }
            const auto itsHeight = side * gap.height;
            if (!(itsHeight > Zero<Float>()) && (!leaves || itsHeight < -Half<Float>() * seen))
            {
                return step == 0 || leaves ? WaveCrossing{from, gap.slopes}
                                           : closing(before, gapBefore, from, gap, side);
            }
            leaves = leaves && !(itsHeight > Zero<Float>());
            if (!(from < to) || (side * (y(origin) + rising * from) > highest && !(sinking > Zero<Float>())))
            {
                return {};
            }
            before = from;
            gapBefore = max(itsHeight, Zero<Float>());
            // how fast the gap to the waves that it takes may close, and how far the others reach out of them
            const auto closes = max(steepestOf(taken) * across + sinking, static_cast<Float>(1e-6));
            const auto free = taken > seen ? gapBefore - Others * taken : gapBefore;
            // (at least a part of the shortest waves that it sees)
            from = min(from + max(free / closes, max(Half<Float>() * seen, shortest)), to);
            shortest *= growing;
        }
        return {};
    }
}
