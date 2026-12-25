#include "raytracing/geometry/forms/csg/CSGOperand.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/transform_matrix.h"

#include <cassert>

namespace raytracer
{
    CSGOperand::CSGOperand(std::unique_ptr<const Form> formIn, const TransformInfo& transform) noexcept
        : ownedForm(std::move(formIn)), form(ownedForm.get()), placed()
    {
        place(transform);
    }

    CSGOperand::CSGOperand(const Form* borrowed, const TransformInfo& transform) noexcept : form(borrowed), placed()
    {
        place(transform);
    }

    void CSGOperand::place(const TransformInfo& transform) noexcept
    {
        assert(form && form->isSolid());
        placed = !allTrue(transform.translation == Zero<Float3>()) || !allTrue(transform.rotation == Zero<Float3>())
            || !allTrue(transform.scale == One<Float3>());
        modelMatrix = transformMatrix(transform);
        transposeInverseModelMatrix = transpose(inverse(modelMatrix));
        bounding = placed ? primitives::transform(form->getBounding(), modelMatrix) : form->getBounding();
    }

    const Form& CSGOperand::getForm() const noexcept
    {
        return *form;
    }

    bool CSGOperand::isBorrowed() const noexcept
    {
        return !ownedForm;
    }

    bool CSGOperand::isPlaced() const noexcept
    {
        return placed;
    }

    const AxisAlignedBoundingBox& CSGOperand::getBounding() const noexcept
    {
        return bounding;
    }

    const MFloat4x4& CSGOperand::getModelMatrix() const noexcept
    {
        return modelMatrix;
    }

    RayCast CSGOperand::toFormSpace(const RayCast& rayCast) const noexcept
    {
        if (!placed)
        {
            return rayCast;
        }
        // (v * M is M's transpose times v: the inverse of the model matrix times the point and the direction)
        return RayCast(
            Ray(rayCast.ray.origin * transposeInverseModelMatrix, rayCast.ray.direction * transposeInverseModelMatrix),
            rayCast.cullingMask, rayCast.originIds, rayCast.maxDistance
        );
    }

    Float4 CSGOperand::toNodeSpace(const Float4& normal) const noexcept
    {
        return placed ? normalize3(transposeInverseModelMatrix * normal) : normal;
    }

    SurfaceDifferentials
    CSGOperand::toNodeSpace(const SurfaceDifferentials& differentials, const Float4& normal) const noexcept
    {
        return placed ? differentials.placed(transposeInverseModelMatrix, normal) : differentials;
    }

    UInt_32 CSGOperand::getMaterial() const noexcept
    {
        return material;
    }

    void CSGOperand::setMaterial(const UInt_32 value) noexcept
    {
        material = value;
    }
}
