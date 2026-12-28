#pragma once

#include <vectorization.h>

namespace raytracer::color
{
    using namespace vectorization;

    // The luminance of linear sRGB (Rec. 709 weights; w doesn't count)
    [[nodiscard]] Float rgbLuminance(const Float4& rgb) noexcept;
}
