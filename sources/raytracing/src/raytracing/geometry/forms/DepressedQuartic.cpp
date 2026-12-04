#include "raytracing/geometry/forms/DepressedQuartic.h"
#include "../../../stdafx.h"

#include <numbers>

namespace raytracer
{
    namespace
    {
        const Float4 SignBit{NegativeZero<Float4>()};

        // Added to a divisor, it changes none but 0
        const Float4 Nudge{static_cast<Float>(1e-12)};

        const Float4 Two{vectorization::Two<Float4>()};
        const Float4 Four{static_cast<Float>(4)};
        const Float4 Six{static_cast<Float>(6)};

        // The cosine (lane x) and the sine (y) of a third of an angle up to pi as polynomials of the cosine h of its
        // half, the sine per the sine of the half: within 1e-5 and 5e-5
        const Float4 Thirds0{
            static_cast<Float>(0.5000094), static_cast<Float>(0.8659796), Zero<Float>(), Zero<Float>()
        };
        const Float4 Thirds1{
            static_cast<Float>(0.5768486), static_cast<Float>(-0.3308466), Zero<Float>(), Zero<Float>()
        };
        const Float4 Thirds2{
            static_cast<Float>(-0.1066683), static_cast<Float>(0.2179575), Zero<Float>(), Zero<Float>()
        };
        const Float4 Thirds3{
            static_cast<Float>(0.0386253), static_cast<Float>(-0.1186104), Zero<Float>(), Zero<Float>()
        };
        const Float4 Thirds4{
            static_cast<Float>(-0.0088223), static_cast<Float>(0.0322200), Zero<Float>(), Zero<Float>()
        };

        // Twice the cosines of such a third turned by a third of a turn, turned back by it, and itself, per its cosine
        // and its sine: a cubic's three roots in rising order
        const Float4 RootCosines{
            NegativeOne<Float>(), NegativeOne<Float>(), vectorization::Two<Float>(), Zero<Float>()
        };
        const Float4 RootSines{
            -std::numbers::sqrt3_v<Float>, std::numbers::sqrt3_v<Float>, Zero<Float>(), Zero<Float>()
        };

        // Per crossing: before or after the lowest point of its span
        const Float4 Sides{NegativeOne<Float>(), One<Float>(), NegativeOne<Float>(), One<Float>()};

        // The most steps on the quartic, and how little of the way a step is that is the last one: each leaves about
        // the cube of the error before it
        constexpr ASizeT MaxSteps = 10;
        const Float4 LastStep{static_cast<Float>(0.01)};
    }

    bool DepressedQuartic::Crossings::empty() const noexcept
    {
        return allTrue(missed);
    }

    Float4 DepressedQuartic::Crossings::distances() const noexcept
    {
        return multiplyAdd(ways, Sides, lowest);
    }

    Float4 DepressedQuartic::Crossings::refined(const Float4& values, const Float4& slopes) const noexcept
    {
        const auto limit = Half<Float4>() * ways;
        const auto refinedWays = ways - clamp(values / (slopes * Sides + Nudge), limit ^ SignBit, limit);
        return blendMasked(multiplyAdd(refinedWays, Sides, lowest), Infinity<Float4>(), missed);
    }

    DepressedQuartic::Extrema DepressedQuartic::extrema() const noexcept
    {
        // the roots of t^3 + p/2 t + q/4
        const auto u = p * Float4(static_cast<Float>(-1.0 / 6.0));
        const auto v = q * Float4(static_cast<Float>(-1.0 / 8.0));
        const auto reduced = negativeMultiplyAdd(u * u, u, v * v);
        if (isNegative(reduced) == 0)
        {
            const auto root = cbrt(max(abs(v) + sqrt(reduced), Nudge)) | (v & SignBit);
            return {root + u / root, true};
        }
        // sqrt(u) times twice the cosines of a third of the angle whose cosine is v / u^1.5
        const auto scale = sqrt(u);
        const auto cosines = v / (u * scale);
        const auto halves =
            sqrt(Half<Float4>() * max(addSubtract(One<Float4>(), cosines ^ SignBit), Zero<Float4>()));
        const auto h = xxxx(halves);
        const auto thirds = multiplyAdd(
            multiplyAdd(multiplyAdd(multiplyAdd(Thirds4, h, Thirds3), h, Thirds2), h, Thirds1), h, Thirds0
        );
        return {scale * multiplyAdd(RootCosines, xxxx(thirds), RootSines * yyyy(thirds) * yyyy(halves)), false};
    }

    DepressedQuartic::Crossings
    DepressedQuartic::crossings(const Extrema& extrema, const Float4& values, const Float4& reach) const noexcept
    {
        // Each crossing lies beside the lowest point of its span, before or after it: the outer two (lanes x and w)
        // and, where the line leaves the solid in between, the inner two, on the way to the highest point
        const auto lowest = xxzz(extrema.distances);
        const auto drops = xxzz(values) ^ SignBit;
        const auto leaves = !extrema.single && y(values) > Zero<Float>();
        const auto missed = blend<false, true, true, false>(
            drops <= Zero<Float4>(), leaves ? drops <= Zero<Float4>() : MaskAll<Float4::VectorBoolType>()
        );
        if (allTrue(missed))
        {
            return {lowest, Zero<Float4>(), missed};
        }

        // A guess at the way there. Outwards, where the parabola that touches the quartic in its lowest point or the
        // pure quartic w^4 has risen by the drop, the nearer of them. Inwards, between the extrema, it rises about as
        // (w (2 - w))^2 (the way w from 0 to 1, the rise from 0 to 1), as between two equally low points.
        const auto knownDrops = max(drops, Zero<Float4>());
        const auto halfBend = multiplyAdd(Six * lowest, lowest, p);
        const auto rises = knownDrops
            / max(blend<false, true, true, false>(halfBend, knownDrops + yyyy(values)), Nudge);
        const auto roots = sqrt(blend<false, true, true, false>(knownDrops, rises));
        const auto fourthRoots = sqrt(blend<false, true, true, false>(roots, One<Float4>() - roots));
        const auto gaps = abs(yyyy(extrema.distances) - lowest);
        auto ways = blend<false, true, true, false>(
            min(sqrt(rises), fourthRoots), negativeMultiplyAdd(gaps, fourthRoots, gaps)
        );

        // Halley's steps, kept between the ways known to end inside the solid and outside of it, else half the way
        auto inside = Zero<Float4>();
        auto outside = blend<false, true, true, false>(negativeMultiplyAdd(lowest, Sides, reach), gaps);
        for (auto step = Zero<ASizeT>(); step < MaxSteps; ++step)
        {
            const auto distances = multiplyAdd(ways, Sides, lowest);
            const auto squares = distances * distances;
            const auto value = multiplyAdd(multiplyAdd(squares + p, distances, q), distances, c);
            const auto slope = multiplyAdd(multiplyAdd(Four, squares, Two * p), distances, q) * Sides;
            const auto halfBendThere = multiplyAdd(Six, squares, p);
            const auto beyond = value > Zero<Float4>();
            inside = blendMasked(ways, inside, beyond);
            outside = blendMasked(outside, ways, beyond);
            const auto next = ways - value * slope / (multiplySub(slope, slope, value * halfBendThere) + Nudge);
            const auto kept = (next >= inside) & (next <= outside);
            const auto previous = ways;
            ways = blendMasked(Half<Float4>() * (inside + outside), next, kept);
            if (allTrue(missed | (abs(ways - previous) <= LastStep * ways)))
            {
                break;
            }
        }
        return {lowest, ways, missed};
    }
}
