#pragma once

#include "../../TransformInfo.h"
#include "../Form.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // An operand of a CSG node: a solid form, placed in the node's space by a transform of its own (scaled, rotated and
    // translated as an object is). It owns its form, or borrows one that the resources hold (a mesh).
    class CSGOperand
    {
    public:
      explicit CSGOperand(std::unique_ptr<const Form> form, const TransformInfo& transform = TransformInfo()) noexcept;

      explicit CSGOperand(const Form* borrowed, const TransformInfo& transform = TransformInfo()) noexcept;

      [[nodiscard]] const Form& getForm() const noexcept;

      // Whether its transform moves the form at all
      [[nodiscard]] bool isPlaced() const noexcept;

      // The form's bounds in the node's space (not for an infinite form)
      [[nodiscard]] const AxisAlignedBoundingBox& getBounding() const noexcept;

      [[nodiscard]] const MFloat4x4& getModelMatrix() const noexcept;

      // The ray in the form's space: the same distances along it, its direction scaled with the space
      [[nodiscard]] RayCast toFormSpace(const RayCast& rayCast) const noexcept;

      // A normal of the form in the node's space
      [[nodiscard]] Float4 toNodeSpace(const Float4& normal) const noexcept;

    private:
        std::unique_ptr<const Form> ownedForm;
        const Form* form;
        MFloat4x4 modelMatrix;
        MFloat4x4 transposeInverseModelMatrix;
        AxisAlignedBoundingBox bounding;
        bool placed;

        void place(const TransformInfo& transform) noexcept;
    };
}
