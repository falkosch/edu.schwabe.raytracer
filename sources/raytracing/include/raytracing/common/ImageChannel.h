#pragma once

namespace raytracer
{
    // Which of an image's channels a reader takes: all of them (its colour, or what the reader takes by default), or
    // one as a grey value (an MTL file's -imfchan r, g, b, m and l: glTF packs a material's roughness in green and
    // its metalness in blue of one image)
    enum class ImageChannel
    {
        All,
        Red,
        Green,
        Blue,
        // the opacity of an image that has one
        Alpha,
        Luminance,
    };
}
