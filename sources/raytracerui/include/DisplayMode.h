#pragma once

#include <vectorization.h>

namespace raytracerui
{
    using namespace vectorization;

    // What the window shows of a render, and what Save As saves: the image, the timing map, the depth map or the
    // spectral image (the bins' colours on screen, the bins in the file). Every render keeps all four, so a change of
    // the mode shows the last render's other output without rendering again (RaytracerUI::setDisplayMode)
    enum class DisplayMode : ASizeT { Image, TimingMap, DepthMap, SpectralImage };

    // The number of display modes, which E cycles through
    constexpr ASizeT DisplayModes = 4;
}
