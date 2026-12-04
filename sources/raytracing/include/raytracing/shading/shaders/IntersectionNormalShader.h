#pragma once

#include "../ObjectShader.h"

namespace raytracer {
  using namespace vectorization;

  class IntersectionNormalShader : public Shader<ObjectShader, FacetIntersection, Float4> {
  public:
    IntersectionNormalShader() noexcept;

    ~IntersectionNormalShader() override;

    [[nodiscard]] Float4
    sample(const ObjectShader &objectShader, const FacetIntersection &intersection) const noexcept override;
  };
}
