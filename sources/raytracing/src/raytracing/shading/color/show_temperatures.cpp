#include "raytracing/shading/color/show_temperatures.h"

#include "raytracing/shading/color/palette_color.h"
#include "raytracing/shading/heat/TemperatureScale.h"

namespace raytracer::color
{
    void showTemperatures(
        const Float4* const linearRGB, Float4* const displayed, const ASizeT count,
        const TemperatureScale& temperatures, const TemperatureSpan& span, const Palette palette
    ) noexcept
    {
        // (a span of nothing has a step at its temperature)
        const auto perKelvin = One<Float>() / max(span.high - span.low, Epsilon<Float>());
        for (auto first = Zero<ASizeT>(); first < count; first += Float8::SIZE)
        {
            const auto pixels = min(Float8::SIZE, count - first);
            auto signals = Zero<Float8>();
            for (auto lane = Zero<ASizeT>(); lane < pixels; ++lane)
            {
                signals[lane] = y(linearRGB[first + lane]);
            }
            const auto places = (temperatures.temperatures(signals) - Float8(span.low)) * Float8(perKelvin);
            for (auto lane = Zero<ASizeT>(); lane < pixels; ++lane)
            {
                displayed[first + lane] = paletteColor(palette, places[lane]);
            }
        }
    }
}
