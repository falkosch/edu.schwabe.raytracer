#include "raytracing/SubSampleSpread.h"
#include "../stdafx.h"

namespace raytracer
{
    SubSampleSpread::SubSampleSpread() noexcept : count(), sum(), sumOfSquares()
    {
    }

    void SubSampleSpread::add(const Float4& rgb) noexcept
    {
        const auto value = displayValue(rgb);
        count += One<Float>();
        sum += value;
        sumOfSquares += value * value;
    }

    Float SubSampleSpread::error() const noexcept
    {
        if (!(count > One<Float>()))
        {
            return Zero<Float>();
        }
        const auto mean = sum / count;
        const auto variance = max(Zero<Float>(), (sumOfSquares - sum * mean) / (count - One<Float>()));
        return vectorization::sqrt(variance / count);
    }

    Float SubSampleSpread::displayValue(const Float4& rgb) noexcept
    {
        return displayValueOf(luminanceOf(rgb));
    }

    Float SubSampleSpread::luminanceOf(const Float4& rgb) noexcept
    {
        // Rec. 709's luminance weights
        const Float4 weights(
            static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722), Zero<Float>()
        );
        return max(Zero<Float>(), dot3(rgb, weights));
    }

    Float SubSampleSpread::displayValueOf(const Float luminance) noexcept
    {
        return vectorization::pow(luminance / (One<Float>() + luminance), One<Float>() / static_cast<Float>(2.2));
    }

    Float SubSampleSpread::pairedError(
        const Float8* const pixel, const Float8* const partner, const ASizeT blocks, const ASizeT count
    ) noexcept
    {
        auto squares = Zero<Float8>();
        auto sums = Zero<Float8>();
        for (auto block = Zero<ASizeT>(); block < blocks; ++block)
        {
            const auto difference = pixel[block] - partner[block];
            squares += difference * difference;
            sums += pixel[block];
        }
        const auto n = static_cast<Float>(count);
        // the variance of the mean of n sub-samples: the squared differences' sum per 2 n^2
        const auto linear = vectorization::sqrt(horizontalSum(squares) / (Two<Float>() * n * n));
        const auto mean = horizontalSum(sums) / n;
        return Half<Float>() * (displayValueOf(mean + linear) - displayValueOf(max(Zero<Float>(), mean - linear)));
    }
}
