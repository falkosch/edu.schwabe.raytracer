#pragma once

#include <memory>
#include <string>

namespace raytracer
{
    class HDRImage;

    // Loads an OpenEXR file's R, G and B channels (tinyexr), or its only channel into all three: half or 32-bit floats,
    // scanlines or tiles, the data window, the top row first in the file; w is 0. nullptr on failure
    [[nodiscard]] std::unique_ptr<HDRImage> loadEXR(const std::string& filename);
}
