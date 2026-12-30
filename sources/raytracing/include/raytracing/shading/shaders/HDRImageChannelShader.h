#pragma once

#include "../../common/HDRImage.h"
#include "../../common/ImageChannel.h"
#include "GradientShader.h"

namespace raytracer {
  using namespace vectorization;

  // One channel of an image as a grey value (in x, y and z): a material's roughness from the green of an image that
  // packs several values (glTF's occlusion, roughness and metalness), where HDRImageShader gives its colour
  class HDRImageChannelShader : public GradientShader {
    const HDRImage *image;
    TextureWrap wrap;
    // what each of red, green and blue adds to the value: 1 for the channel, Rec. 709's for the luminance
    Float4 weights;

  public:
    // channel: Red, Green, Blue or Luminance (All and Alpha, which an HDRImage doesn't have, count as Luminance)
    HDRImageChannelShader(const HDRImage &image, ImageChannel channel, TextureWrap wrap = TextureWrap::Repeat) noexcept;

    ~HDRImageChannelShader() override;

    [[nodiscard]] Float4
    sample(const ObjectShader &objectShader, const FacetIntersection &intersection) const noexcept override;

    [[nodiscard]] Float4
    gradient(const ObjectShader &object, const FacetIntersection &intersection) const noexcept override;

    [[nodiscard]] bool samplesImage() const noexcept override;
  };
}
