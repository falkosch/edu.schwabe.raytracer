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

    // In place of a material: the whole object
    static constexpr UInt_32 AnyMaterial = ~UInt_32{};

    // The nearest crossing of the ray with the bounds of the part of the object that is of the material
    // (FacetIntersection::material, Form::findMaterialSpans; AnyMaterial: of the object), as findNearestIntersection
    // gives the object's: where a scattering medium ends. within: whether the crossing lies inside the object (the
    // part of another material goes on behind it) and not on its surface. The whole object's, on its surface, unless
    // an override knows of parts.
    [[nodiscard]] virtual Float findMaterialCrossing(
        const RayCast& rayCast, const FacetIntersection* originIntersection, UInt_32 material,
        FacetIntersection& intersectionOut, bool& within
    ) const noexcept;

  protected:
    MFloat4x4 modelMatrix, transposeInverseModelMatrix;

    TransformInfo transformInfo;

    void updateModelMatrix() noexcept;

    virtual void updateBounding() noexcept = 0;
  };
}
