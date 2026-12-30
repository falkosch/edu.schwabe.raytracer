#include "raytracing/shading/shaders/LayerPlace.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/FacetIntersection.h"

namespace raytracer
{
    namespace
    {
        // The patches' noise: its octaves and how much each counts of the one before
        constexpr ASizeT PatchOctaves = 5;
        constexpr auto PatchGain = static_cast<Float>(0.6);

        // The sharpest an edge gets, as a share of what it lies at: finer than the rounding of the values
        constexpr auto Sharpest = static_cast<Float>(1e-6);

        // 3 t^2 - 2 t^3 of t within 0 and 1
        [[nodiscard]] Float4 smoothStep(const Float4& t) noexcept
        {
            const auto within = min(max(t, Zero<Float4>()), One<Float4>());
            return within * within * (Float4(static_cast<Float>(3)) - within - within);
        }

        // The share of the surface where the noise lies below a value: its values spread as a bell curve of the
        // deviation 1/4 (measured: within 0.003 from 0.01 to 0.99). Its integral, by Bowling et al. 2009, "A logistic
        // approximation to the cumulative normal distribution"
        [[nodiscard]] Float levelOf(const Float value) noexcept
        {
            constexpr auto Linear = static_cast<Float>(1.5976);
            constexpr auto Cubic = static_cast<Float>(0.070565992);
            const auto deviations = static_cast<Float>(4) * value;
            return One<Float>()
                / (One<Float>() + vectorization::exp(-deviations * (Linear + Cubic * deviations * deviations)));
        }

        // The level at which patches end whose edges blend over soft levels below it, so that they cover the share: the
        // lowest places first, none at 0 and all at 1. The blending counts half, but for what of it lies below the
        // lowest or above the highest level
        [[nodiscard]] Float edgeOf(const Float share, const Float soft) noexcept
        {
            const auto less = min(share, One<Float>() - share);
            const auto halfSoft = Half<Float>() * soft;
            // a branch: the root is for the few shares near the ends
            const auto edge = less < halfSoft ? vectorization::sqrt(Two<Float>() * soft * less) : less + halfSoft;
            return share < Half<Float>() ? edge : One<Float>() + soft - edge;
        }

        // How fast a limit's share goes from 0 to 1 over the range
        [[nodiscard]] Float steepnessOf(const Float edge, const Float range) noexcept
        {
            const auto least = Sharpest * (One<Float>() + vectorization::abs(edge));
            return One<Float>() / max(range, least);
        }
    }

    LayerPlace::LayerPlace() noexcept
        : edges(Zero<Float4>()), steepness(Zero<Float4>()), offsets(One<Float4>()),
          noise(Zero<UInt_32>(), PatchOctaves, PatchGain, NoiseShape::Smooth), cover(One<Float>()), perSize(),
          softness(One<Float>())
    {
    }

    void LayerPlace::setHeights(const Float lowest, const Float highest, const Float blend) noexcept
    {
        const auto unlimited = std::numeric_limits<Float>::infinity();
        // (a limit that is no number is none)
        const auto fromBelow = vectorization::abs(lowest) < unlimited;
        const auto fromAbove = vectorization::abs(highest) < unlimited;
        edges[0] = fromBelow ? lowest : Zero<Float>();
        steepness[0] = fromBelow ? steepnessOf(lowest, blend) : Zero<Float>();
        offsets[0] = fromBelow ? Half<Float>() : lowest == unlimited ? Zero<Float>() : One<Float>();
        edges[1] = fromAbove ? highest : Zero<Float>();
        steepness[1] = fromAbove ? -steepnessOf(highest, blend) : Zero<Float>();
        offsets[1] = fromAbove ? Half<Float>() : highest == -unlimited ? Zero<Float>() : One<Float>();
    }

    void LayerPlace::setSlopes(const Float flattest, const Float steepest, const Float blend) noexcept
    {
        // by the cosine, which the normal's y is: from its value where the limit's blending begins to that where it
        // ends, so that both ends lie at their angles, without an inverse cosine per hit
        const auto half = Half<Float>() * max(blend, Zero<Float>());
        const auto cosineAt = [](const Float angle)
        {
            return vectorization::cos(clamp(angle, Zero<Float>(), Pi<Float>()));
        };
        const auto fromFlat = flattest > Zero<Float>();
        const auto flat = cosineAt(flattest - half);
        const auto flatRange = flat - cosineAt(flattest + half);
        edges[2] = fromFlat ? flat - Half<Float>() * flatRange : Zero<Float>();
        steepness[2] = fromFlat ? -steepnessOf(One<Float>(), flatRange) : Zero<Float>();
        offsets[2] = fromFlat ? Half<Float>() : One<Float>();
        const auto fromSteep = steepest < Pi<Float>();
        const auto steep = cosineAt(steepest + half);
        const auto steepRange = cosineAt(steepest - half) - steep;
        edges[3] = fromSteep ? steep + Half<Float>() * steepRange : Zero<Float>();
        steepness[3] = fromSteep ? steepnessOf(One<Float>(), steepRange) : Zero<Float>();
        offsets[3] = fromSteep ? Half<Float>() : One<Float>();
    }

    void LayerPlace::setPatches(
        const Float coverIn, const Float size, const Float softnessIn, const UInt_32 seed
    ) noexcept
    {
        cover = clamp(coverIn, Zero<Float>(), One<Float>());
        perSize = size > Zero<Float>() ? One<Float>() / size : Zero<Float>();
        softness = clamp(softnessIn, Sharpest, One<Float>());
        noise = OctaveNoise(seed, PatchOctaves, PatchGain, NoiseShape::Smooth);
    }

    bool LayerPlace::hasPatches() const noexcept
    {
        return perSize > Zero<Float>();
    }

    Float LayerPlace::shareAt(const FacetIntersection& hit) const noexcept
    {
        // the heights and the slopes side by side: y, y, the normal's y twice
        const auto values = blend<false, false, true, true>(yyyy(hit.vertex), yyyy(hit.smoothedNormal));
        const auto within = smoothStep(multiplyAdd(values - edges, steepness, offsets));
        const auto halves = within * zwxy(within);
        const auto share = cover * x(halves) * y(halves);
        // a branch: where the limits or the cover decide alone, no noise is needed
        if (!hasPatches() || !(share > Zero<Float>()) || share >= One<Float>())
        {
            return share;
        }
        const auto width = hit.width * perSize;
        const auto level = levelOf(w(noise.at(hit.vertex * Float4(perSize), width)));
        const auto soft = min(softness + width, One<Float>());
        const auto covered = clamp((edgeOf(share, soft) - level) / soft, Zero<Float>(), One<Float>());
        // patches as small as the ray show their mean
        const auto lost = min(width, One<Float>());
        return covered + (share - covered) * lost;
    }
}
