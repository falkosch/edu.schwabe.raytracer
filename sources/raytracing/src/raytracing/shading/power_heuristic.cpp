#include "raytracing/shading/power_heuristic.h"
#include "../../stdafx.h"

namespace raytracer
{
    Float powerHeuristic(const Float samples, const Float pdf, const Float otherSamples, const Float otherPdf) noexcept
    {
        const auto weighted = samples * pdf;
        if (!(weighted > Zero<Float>()))
        {
            return Zero<Float>();
        }
        const auto ratio = otherSamples * otherPdf / weighted;
        return One<Float>() / (One<Float>() + sqr(ratio));
    }

    Float8 powerHeuristic(
        const Float samples, const Float8& pdf, const Float otherSamples, const Float8& otherPdf
    ) noexcept
    {
        const auto weighted = Float8(samples) * pdf;
        const auto ratio = Float8(otherSamples) * otherPdf / weighted;
        return select(
            weighted > Zero<Float8>(), One<Float8>() / multiplyAdd(ratio, ratio, One<Float8>()), Zero<Float8>()
        );
    }
}
