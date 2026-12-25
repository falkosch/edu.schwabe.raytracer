#pragma once

#include "../../common/HDRImage.h"
#include "../ObjectShader.h"

namespace raytracer {
  using namespace vectorization;

  class HDRImageShader : public Shader<ObjectShader, FacetIntersection, Float4> {
    const HDRImage *image;
    TextureWrap wrap;

  public:
    explicit HDRImageShader(const HDRImage &image, TextureWrap wrap = TextureWrap::Repeat) noexcept;

    ~HDRImageShader() override;

    [[nodiscard]] Float4
    sample(const ObjectShader &objectShader, const FacetIntersection &intersection) const noexcept override;

    [[nodiscard]] bool samplesImage() const noexcept override;
  };
}
