#pragma once

namespace raytracer::color
{
    // The colours that a display shows a single signal in, from dark to bright: what an image intensifier's phosphor
    // glows in, or a camera's false colours
    enum class Palette
    {
        // white for the most, black for none, and the other way round
        WhiteHot,
        BlackHot,
        // the phosphors of image intensifiers: P43 (yellowish green) and P45 (bluish white)
        GreenPhosphor,
        WhitePhosphor,
        // black over violet, red and orange to white, as iron glows
        Iron,
        // from blue over green, yellow and red to white: the steps between similar signals show
        Rainbow
    };

    constexpr auto Palettes = 6;
}
