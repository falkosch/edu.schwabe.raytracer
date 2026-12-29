#include "raytracing/shading/sky/uncovered_share.h"
#include "../../../stdafx.h"

#include <cmath>

namespace raytracer::sky
{
    Float uncoveredShare(const Float radius, const Float coverRadius, const Float apart) noexcept
    {
        if (apart >= radius + coverRadius || !(coverRadius > Zero<Float>()))
        {
            return One<Float>();
        }
        if (apart <= coverRadius - radius)
        {
            return Zero<Float>();
        }
        // in the disc's radii
        const auto cover = coverRadius / radius;
        const auto between = apart / radius;
        if (between <= One<Float>() - cover)
        {
            return One<Float>() - cover * cover;
        }
        // the two circles' common area: of each the sector to where they cross without its triangle
        const auto segment = [](const Float cosine)
        {
            const auto limited = clamp(cosine, NegativeOne<Float>(), One<Float>());
            return std::acos(limited) - limited * vectorization::sqrt(One<Float>() - limited * limited);
        };
        const auto ofDisc = (between * between + One<Float>() - cover * cover) / (Two<Float>() * between);
        const auto ofCover = (between * between + cover * cover - One<Float>()) / (Two<Float>() * between * cover);
        const auto common = segment(ofDisc) + cover * cover * segment(ofCover);
        return clamp(One<Float>() - common * ReciprocalPi<Float>(), Zero<Float>(), One<Float>());
    }
}
