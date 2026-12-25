#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class HDRImage;

    // An image that a mesh keeps as bytes (CutoutMask, NormalMap), or a level of its mip chain, as BilinearTexels takes
    // it; its texels lie after those of the finer levels
    struct TexelLevel
    {
        // width, height, width, height
        Float4 resolutionf;
        Int4 resolutioni;

        // the index of its first texel among those of all levels
        ASizeT firstTexel;

        // The levels of an image that has its mip levels (HDRImage::buildMipLevels), the image first
        [[nodiscard]] static std::vector<TexelLevel> chainOf(const HDRImage& image);
    };
}
