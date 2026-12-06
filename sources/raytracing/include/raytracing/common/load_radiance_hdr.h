#pragma once

#include <memory>
#include <string>

namespace raytracer
{
    class HDRImage;

    // Loads a Radiance RGBE file (.hdr; FORMAT=32-bit_rle_rgbe or no format line, XYZE isn't read): run-length encoded
    // scanlines (widths 8 to 32767), flat ones and the old-style run-length encoding, any of the eight orientations of
    // the resolution line (Radiance's "-Y <height> +X <width>" the usual one). The pixels as Radiance reads them, each
    // mantissa in the middle of its step; EXPOSURE lines are ignored; w is 0. nullptr on failure
    [[nodiscard]] std::unique_ptr<HDRImage> loadRadianceHDR(const std::string& filename);
}
