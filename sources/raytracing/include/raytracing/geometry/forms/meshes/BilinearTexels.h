#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The four texels around a point of an image that repeats, and their weights: as HDRImage::sampleBilinear takes
    // them (between the texels' centers, the rows from the bottom), for the images a mesh keeps as bytes (CutoutMask,
    // NormalMap)
    struct [[nodiscard]] BilinearTexels
    {
        // the indices of the texels (x0, y0), (x1, y0), (x0, y1) and (x1, y1) in the image's rows, within the image
        // also for coordinates that are no numbers
        Int4 indices;

        // their weights, which sum to 1
        Float4 weights;

        // texCoords: u and v in x and y; the resolutions: width, height, width, height
        BilinearTexels(const Float4& texCoords, const Float4& resolutionf, const Int4& resolutioni) noexcept;
    };
}
