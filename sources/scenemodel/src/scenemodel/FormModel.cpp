#include "scenemodel/FormModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const FormModel& a, const FormModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [kind, boxMapping, mesh, fit, bottomRadius, topRadius, radius, rounding, size, tubeRadius,
                         angle, width, hollowness, bottomSize, topSize, operation, operands, cutouts] = a;
            const auto& [otherKind, otherBoxMapping, otherMesh, otherFit, otherBottomRadius, otherTopRadius,
                         otherRadius, otherRounding, otherSize, otherTubeRadius, otherAngle, otherWidth,
                         otherHollowness, otherBottomSize, otherTopSize, otherOperation, otherOperands,
                         otherCutouts] = b;
            return kind == otherKind && boxMapping == otherBoxMapping && mesh == otherMesh && fit == otherFit
                && bottomRadius == otherBottomRadius && topRadius == otherTopRadius && radius == otherRadius
                && rounding == otherRounding && allTrue(size == otherSize) && tubeRadius == otherTubeRadius
                && angle == otherAngle && width == otherWidth && allTrue(bottomSize == otherBottomSize)
                && allTrue(topSize == otherTopSize) && hollowness == otherHollowness && operation == otherOperation
                && operands == otherOperands && cutouts == otherCutouts;
        }
    }

    FormModel FormModel::of(const FormKind kind)
    {
        FormModel form;
        form.kind = kind;
        switch (kind)
        {
        case FormKind::Cone:
            form.bottomRadius = One<Float>();
            form.topRadius = Zero<Float>();
            break;
        case FormKind::RoundedCylinder:
            form.radius = One<Float>();
            break;
        case FormKind::Link:
            form.tubeRadius = static_cast<Float>(0.15);
            break;
        case FormKind::CSG:
            {
                // a death star: the sphere without a smaller one that bites into it at the front, right and top
                FormOperandModel bite{of(FormKind::Sphere), {}};
                bite.placement.scale = Float3(static_cast<Float>(0.6));
                bite.placement.translation =
                    Float3(static_cast<Float>(0.7), static_cast<Float>(0.3), static_cast<Float>(0.4));
                form.operands = {FormOperandModel{of(FormKind::Sphere), {}}, bite};
                break;
            }
        case FormKind::CSGLayer:
            {
                // a perforated plate: a flat box with 4 x 4 round holes
                FormOperandModel plate{of(FormKind::Box), {}};
                plate.placement.scale = Float3(One<Float>(), static_cast<Float>(0.15), One<Float>());
                FormOperandModel holes{of(FormKind::Cylinder), {}};
                holes.placement.scale =
                    Float3(static_cast<Float>(0.15), static_cast<Float>(0.3), static_cast<Float>(0.15));
                holes.count = {4, 1, 4};
                holes.spacing = Float3(Half<Float>(), Zero<Float>(), Half<Float>());
                form.operands = {plate};
                form.cutouts = {holes};
                break;
            }
        default:
            break;
        }
        return form;
    }

    bool FormModel::operator==(const FormModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
