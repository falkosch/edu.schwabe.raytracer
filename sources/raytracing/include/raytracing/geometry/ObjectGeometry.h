#pragma once

#include "Intersectable.h"
#include "TransformInfo.h"
#include "partitioning/GeometryNode.h"

namespace raytracer
{
  using namespace vectorization;

  class ObjectGeometry : public GeometryNode
  {
  public:
    ObjectGeometry() noexcept;

    ~ObjectGeometry() override;

    void resetModelMatrix() noexcept;

    void rotate(const Float3& rotation) noexcept;

    void translate(const Float3& translation) noexcept;

    void scale(const Float3& scale) noexcept;

  protected:
    MFloat4x4 modelMatrix, transposeInverseModelMatrix;

    TransformInfo transformInfo;

    void updateModelMatrix() noexcept;

    virtual void updateBounding() noexcept = 0;
  };
}
