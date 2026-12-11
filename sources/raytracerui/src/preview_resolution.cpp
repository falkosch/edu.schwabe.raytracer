#include "preview_resolution.h"
#include "stdafx.h"

namespace raytracerui
{
    Size2 previewResolution(const Size2& window, const Size2& maximum) noexcept
    {
        // width, height, width, height: the scale is the smaller of the two ratios, at most 1
        const auto size = xyxy(convert<Float4>(max(window, One<Size2>())));
        const auto ratios = xyxy(convert<Float4>(maximum)) / size;
        const auto scale = min(min(xxxx(ratios), yyyy(ratios)), One<Float4>());
        return max(convert<Size2>(round(size * scale)), One<Size2>());
    }
}
