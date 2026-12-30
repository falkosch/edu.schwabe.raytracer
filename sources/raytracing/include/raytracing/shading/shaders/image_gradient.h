#pragma once

#include "../../common/HDRImage.h"
#include "../../common/TextureWrap.h"
#include "../ObjectShader.h"

namespace raytracer
{
    using namespace vectorization;

    // How much an image's texel grows per length along each axis of the scene at an object's hit (w 0), as the sum of
    // its red, green and blue by the weights: by the texels to each side of the coordinates, or as far from there as
    // the hit's footprint reaches (GradientShader)
    [[nodiscard]] Float4 imageGradient(
        const HDRImage& image, TextureWrap wrap, const Float4& weights, const ObjectShader& object,
        const FacetIntersection& intersection
    ) noexcept;
}
