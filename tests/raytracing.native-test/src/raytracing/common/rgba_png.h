#pragma once

#include <vector>

namespace raytracer::test
{
    // The bytes of a PNG file of width * height texels with an alpha channel (red, green, blue, alpha each; the top row
    // first), uncompressed
    [[nodiscard]] std::vector<unsigned char>
    rgbaPNG(unsigned width, unsigned height, const std::vector<unsigned char>& rgba);
}
