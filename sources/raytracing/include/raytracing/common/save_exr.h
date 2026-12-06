#pragma once

#include "EXRPixelType.h"

#include <string>

namespace raytracer
{
    class HDRImage;

    // Saves x, y and z of each pixel as an OpenEXR file's R, G and B channels (tinyexr): one part of scanlines, the top
    // row first, ZIP compressed, as half or 32-bit floats
    [[nodiscard]] bool saveEXR(const HDRImage& image, const std::string& filename, EXRPixelType pixelType);
}
