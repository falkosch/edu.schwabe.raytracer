#include "raytracing/shading/color/automatic_gain.h"

#include "raytracing/shading/color/rgb_luminance.h"

#include <algorithm>
#include <limits>
#include <vector>

namespace raytracer::color
{
    Float automaticGain(const Float4* const linearRGB, const ASizeT count)
    {
        // the pixels brighter than what shows as white
        constexpr ASizeT BrighterShare = 100;

        const auto step = (count + MostGainSamples - One<ASizeT>()) / MostGainSamples;
        std::vector<Float> luminances;
        luminances.reserve(MostGainSamples);
        for (auto index = Zero<ASizeT>(); index < count; index += step)
        {
            // (a pixel that is no number or infinite tells nothing)
            if (const auto luminance = rgbLuminance(linearRGB[index]);
                luminance >= Zero<Float>() && luminance <= std::numeric_limits<Float>::max())
            {
                luminances.push_back(luminance);
            }
        }
        if (luminances.empty())
        {
            return One<Float>();
        }
        const auto brighter = luminances.size() / BrighterShare;
        const auto white = luminances.end() - static_cast<std::ptrdiff_t>(brighter + One<ASizeT>());
        std::ranges::nth_element(luminances, white);
        // (the reciprocal of a tiny luminance overflows)
        return *white > std::numeric_limits<Float>::min() ? reciprocal(*white) : One<Float>();
    }
}
