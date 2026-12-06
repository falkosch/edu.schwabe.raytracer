#pragma once

namespace raytracer
{
    // The type of the channels HDRImage::saveAsEXR writes
    enum class EXRPixelType
    {
        // 16-bit floats: 11 significant bits (a relative precision of 2^-11), values up to 65504, the common choice for
        // rendered images
        Half,

        // 32-bit floats: the image as it is, for comparisons
        Float,
    };
}
