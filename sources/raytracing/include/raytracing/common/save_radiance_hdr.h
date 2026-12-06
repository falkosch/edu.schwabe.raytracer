#pragma once

#include <string>

namespace raytracer
{
    class HDRImage;

    // Saves x, y and z of each pixel as a Radiance RGBE file (.hdr): 8-bit mantissas sharing an 8-bit exponent, which
    // keeps a channel to within 2^-8 of the pixel's largest one (Radiance's rounding: the mantissas truncated, read
    // back in the middle of their step). Negative channels and NaN become 0, values beyond the format's range
    // (2^127) its largest value, pixels whose largest channel is at most 1e-32 black (Radiance's limit). The top row
    // first ("-Y <height> +X <width>"), the scanlines run-length encoded for widths from 8 to 32767 as Radiance writes
    // them, flat otherwise
    [[nodiscard]] bool saveRadianceHDR(const HDRImage& image, const std::string& filename);
}
