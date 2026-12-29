#include "raytracing/shading/color/automatic_span.h"

#include "raytracing/shading/color/automatic_gain.h"
#include "raytracing/shading/heat/TemperatureScale.h"

#include <algorithm>
#include <limits>
#include <vector>

namespace raytracer::color
{
    TemperatureSpan
    automaticSpan(const Float4* const linearRGB, const ASizeT count, const TemperatureScale& temperatures)
    {
        // the pixels beyond either end
        constexpr ASizeT OutsideShare = 100;

        const auto step = (count + MostGainSamples - One<ASizeT>()) / MostGainSamples;
        std::vector<Float> signals;
        signals.reserve(MostGainSamples);
        for (auto index = Zero<ASizeT>(); index < count; index += step)
        {
            // (a pixel that is no number or infinite tells nothing)
            if (const auto signal = y(linearRGB[index]);
                signal >= Zero<Float>() && signal <= std::numeric_limits<Float>::max())
            {
                signals.push_back(signal);
            }
        }
        if (signals.empty())
        {
            return {TemperatureScale::Least, TemperatureScale::Most};
        }
        const auto outside = static_cast<std::ptrdiff_t>(signals.size() / OutsideShare);
        const auto lowest = signals.begin() + outside;
        const auto highest = signals.end() - (outside + 1);
        std::ranges::nth_element(signals, lowest);
        const auto low = temperatures.temperature(*lowest);
        std::ranges::nth_element(signals, highest);
        const auto high = temperatures.temperature(*highest);
        const auto middle = Half<Float>() * (low + high);
        const auto half = Half<Float>() * max(high - low, LeastSpan);
        return {middle - half, middle + half};
    }
}
