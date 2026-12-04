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
                         angle, width, bottomSize, topSize, hollowness] = a;
            const auto& [otherKind, otherBoxMapping, otherMesh, otherFit, otherBottomRadius, otherTopRadius,
                         otherRadius, otherRounding, otherSize, otherTubeRadius, otherAngle, otherWidth,
                         otherBottomSize, otherTopSize, otherHollowness] = b;
            return kind == otherKind && boxMapping == otherBoxMapping && mesh == otherMesh && fit == otherFit
                && bottomRadius == otherBottomRadius && topRadius == otherTopRadius && radius == otherRadius
                && rounding == otherRounding && allTrue(size == otherSize) && tubeRadius == otherTubeRadius
                && angle == otherAngle && width == otherWidth && allTrue(bottomSize == otherBottomSize)
                && allTrue(topSize == otherTopSize) && hollowness == otherHollowness;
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
