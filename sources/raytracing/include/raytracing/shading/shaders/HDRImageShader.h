#pragma once

#include "../../common/HDRImage.h"
#include "GradientShader.h"

namespace raytracer {
  using namespace vectorization;

  class HDRImageShader : public GradientShader {
    const HDRImage *image;
    TextureWrap wrap;

  public:
    explicit HDRImageShader(const HDRImage &image, TextureWrap wrap = TextureWrap::Repeat) noexcept;

    ~HDRImageShader() override;

    [[nodiscard]] Float4
    sample(const ObjectShader &objectShader, const FacetIntersection &intersection) const noexcept override;

    [[nodiscard]] Float4
    gradient(const ObjectShader &object, const FacetIntersection &intersection) const noexcept override;

    [[nodiscard]] bool samplesImage() const noexcept override;
  };
}
