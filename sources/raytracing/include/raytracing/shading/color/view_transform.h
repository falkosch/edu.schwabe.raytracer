#pragma once

#include <vectorization.h>

namespace raytracer::color
{
    using namespace vectorization;

    // ACES filmic tone mapping (Narkowicz 2015 fit of the RRT+ODT)
    // Input: linear RGB (any working space), Output: display-referred [0,1]
    Float4 acesFilmic(const Float4& linearRGB) noexcept;

    // Simplified AgX view transform (Sobotka): input matrix, log2 encode, polynomial sigmoid, output matrix.
    // Input: linear RGB, Output: display-referred [0,1], already encoded for an sRGB (2.2) display: don't apply
    // srgbEncode() on top (18% grey maps to about 0.5). The transform alone turns colors a few times brighter than the
    // display's white nearly white, whatever their hue (a red light's surface as white as a white one's): from white
    // on, over two stops, a color goes 0.4 of the way to its own proportions at the brightness the transform gives a
    // grey of its brightest channel, and from 8 times white's luminance on, over four stops, back to the transform's
    // white: a lamp shows a pale tint of its color unless it is very bright. Colors up to white and greys are the
    // transform's
    Float4 agx(const Float4& linearRGB) noexcept;

    // A row of colours, each times the scale (an exposure), through agx, bit for bit: two colours below the
    // display's white, which the transform alone gives, share its vector
    void agx(const Float4* linearRGB, Float4* displayed, ASizeT count, const Float4& scale) noexcept;

    // IEC 61966-2-1 sRGB transfer functions (piecewise: linear segment + gamma curve)
    Float4 srgbEncode(const Float4& linear) noexcept;
    Float4 srgbDecode(const Float4& encoded) noexcept;
}
