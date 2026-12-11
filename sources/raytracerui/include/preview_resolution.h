#pragma once

#include <vectorization.h>

namespace raytracerui
{
    using namespace vectorization;

    // A fast preview's resolution: the window's size scaled down to fit within maximum, its aspect ratio kept (a 1024 x
    // 768 window's preview within 512 x 512 is 512 x 384), the window's own size where it fits; at least 1 x 1
    [[nodiscard]] Size2 previewResolution(const Size2& window, const Size2& maximum) noexcept;
}
