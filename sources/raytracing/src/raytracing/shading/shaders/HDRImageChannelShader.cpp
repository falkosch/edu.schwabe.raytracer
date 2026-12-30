#include "raytracing/shading/shaders/HDRImageChannelShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/shaders/image_gradient.h"

namespace raytracer
{
    HDRImageChannelShader::HDRImageChannelShader(
        const HDRImage& imageIn, const ImageChannel channel, const TextureWrap wrapIn
    ) noexcept
        : image(&imageIn), wrap(wrapIn),
          weights(
              channel == ImageChannel::Red     ? OneX<Float4>()
              : channel == ImageChannel::Green ? OneY<Float4>()
              : channel == ImageChannel::Blue  ? OneZ<Float4>()
                                               : Float4(
                                                     static_cast<Float>(0.2126), static_cast<Float>(0.7152),
                                                     static_cast<Float>(0.0722), Zero<Float>()
                                                 )
          )
    {
    }

    HDRImageChannelShader::~HDRImageChannelShader() = default;

    Float4 HDRImageChannelShader::sample(const ObjectShader&, const FacetIntersection& intersection) const noexcept
    {
        // the same in every lane; w 0, as an image's texels have it
        const auto texel = image->sampleFiltered(intersection.texCoords, intersection.textureFootprint, wrap);
        return zeroW(dot3v(texel, weights));
    }

    Float4 HDRImageChannelShader::gradient(
        const ObjectShader& object, const FacetIntersection& intersection
    ) const noexcept
    {
        return imageGradient(*image, wrap, weights, object, intersection);
    }

    bool HDRImageChannelShader::samplesImage() const noexcept
    {
        return true;
    }
}
