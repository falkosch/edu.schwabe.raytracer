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
        // Rec. 709's luminance weights
        const Float4 weights(
            static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722), Zero<Float>()
        );
        const auto luminance = max(Zero<Float>(), dot3(rgb, weights));
        return vectorization::pow(luminance / (One<Float>() + luminance), One<Float>() / static_cast<Float>(2.2));
    }
}
