#pragma once

#include <raytracing/common/HDRImage.h>

#include <vector>

namespace raytracerui
{
    // The image's pixels first to first + count - 1 as OpenGL takes them with GL_RGBA and GL_FLOAT (four floats per
    // pixel): the image's own in single precision. In high precision (VECTORIZATION_HIGH_PRECISION: four doubles per
    // pixel, for which OpenGL has no pixel type) narrowed into the buffer, which the pointer then points into.
    [[nodiscard]] const vectorization::Float_32* floatPixels(
        const raytracer::HDRImage& image, vectorization::ASizeT first, vectorization::ASizeT count,
        std::vector<vectorization::Float4_32>& buffer
    );
}
