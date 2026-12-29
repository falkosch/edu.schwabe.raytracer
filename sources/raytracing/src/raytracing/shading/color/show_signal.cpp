#include "raytracing/shading/color/show_signal.h"

#include "raytracing/shading/color/palette_color.h"
#include "raytracing/shading/color/view_transform.h"

#include <algorithm>

namespace raytracer::color
{
    void showSignal(
        const Float4* const linearRGB, Float4* const displayed, const ASizeT count, const Float scale,
        const std::optional<Palette> palette
    ) noexcept
    {
        agx(linearRGB, displayed, count, Float4(scale));
        if (palette)
        {
            // (a grey's channels are the same but for the curve's rounding)
            std::for_each_n(displayed, count, [&palette](Float4& color) { color = paletteColor(*palette, y(color)); });
        }
    }
}
