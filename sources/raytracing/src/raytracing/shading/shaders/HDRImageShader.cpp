#include "raytracing/shading/shaders/HDRImageShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/shaders/image_gradient.h"

namespace raytracer
{
    HDRImageShader::HDRImageShader(const HDRImage& imageIn, const TextureWrap wrapIn) noexcept
        : image(&imageIn), wrap(wrapIn)
    {
    }

    HDRImageShader::~HDRImageShader() = default;

    Float4 HDRImageShader::sample(const ObjectShader&, const FacetIntersection& intersection) const noexcept
    {
        return image->sampleFiltered(intersection.texCoords, intersection.textureFootprint, wrap);
    }

    Float4 HDRImageShader::gradient(
        const ObjectShader& object, const FacetIntersection& intersection
    ) const noexcept
    {
        return imageGradient(*image, wrap, OneX<Float4>(), object, intersection);
    }

    bool HDRImageShader::samplesImage() const noexcept
    {
        return true;
    }
}
