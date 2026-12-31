#include "scenemodel/FormModel.h"
#include "../stdafx.h"

#include <algorithm>

namespace scenemodel
{
    namespace
    {
        // A vase as a lathe turns it: up its bulging outside, over the rim and down its inside to the bottom, which is
        // thicker
        constexpr double VaseProfile[][2] = {
            {0, -1},     {0.45, -1},   {0.6, -0.8}, {0.72, -0.5}, {0.75, -0.2},  {0.68, 0.1},  {0.5, 0.4},
            {0.35, 0.65}, {0.3, 0.85}, {0.36, 1},   {0.32, 1},    {0.26, 0.85}, {0.31, 0.65}, {0.46, 0.4},
            {0.64, 0.1}, {0.71, -0.2}, {0.68, -0.5}, {0.56, -0.8}, {0.4, -0.88},  {0, -0.88}};
    }

    bool sameProfile(const std::vector<Float2>& a, const std::vector<Float2>& b) noexcept
    {
        return std::ranges::equal(
            a, b, [](const Float2& first, const Float2& second) { return allTrue(first == second); }
        );
    }

    bool samePath(const std::vector<Float3>& a, const std::vector<Float3>& b) noexcept
    {
        return std::ranges::equal(a, b, [](const Float3& one, const Float3& other) { return allTrue(one == other); });
    }

    namespace
    {
        // The form with its operands' materials, where they have one, at the defaults
        [[nodiscard]] FormModel withDefaultMaterials(FormModel form)
        {
            for (auto* operands : {&form.operands, &form.cutouts})
            {
                for (auto& operand : *operands)
                {
                    if (operand.material)
                    {
                        operand.material = MaterialModel{};
                    }
                    operand.form = withDefaultMaterials(std::move(operand.form));
                }
            }
            return form;
        }
    }

    bool sameShape(const FormModel& a, const FormModel& b)
    {
        if (a.operands.empty() && a.cutouts.empty())
        {
            return a == b;
        }
        return withDefaultMaterials(a) == withDefaultMaterials(b);
    }

    namespace
    {
        [[nodiscard]] bool sameMembers(const FormModel& a, const FormModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [kind, boxMapping, mesh, fit, bottomRadius, topRadius, radius, rounding, size, tubeRadius,
                         angle, width, hollowness, bottomSize, topSize, profile, smoothing, path, landscape,
                         tree, operation, operands, cutouts] = a;
            const auto& [otherKind, otherBoxMapping, otherMesh, otherFit, otherBottomRadius, otherTopRadius,
                         otherRadius, otherRounding, otherSize, otherTubeRadius, otherAngle, otherWidth,
                         otherHollowness, otherBottomSize, otherTopSize, otherProfile, otherSmoothing, otherPath,
                         otherLandscape, otherTree, otherOperation, otherOperands, otherCutouts] = b;
            return kind == otherKind && boxMapping == otherBoxMapping && mesh == otherMesh && fit == otherFit
                && bottomRadius == otherBottomRadius && topRadius == otherTopRadius && radius == otherRadius
                && rounding == otherRounding && allTrue(size == otherSize) && tubeRadius == otherTubeRadius
                && angle == otherAngle && width == otherWidth && allTrue(bottomSize == otherBottomSize)
                && allTrue(topSize == otherTopSize) && hollowness == otherHollowness
                && sameProfile(profile, otherProfile) && smoothing == otherSmoothing && samePath(path, otherPath)
                && landscape == otherLandscape && tree == otherTree && operation == otherOperation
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
        case FormKind::Lathe:
            for (const auto& [radius, height] : VaseProfile)
            {
                form.profile.emplace_back(static_cast<Float>(radius), static_cast<Float>(height));
            }
            form.smoothing = static_cast<Float>(40);
            break;
        case FormKind::TubePath:
            // an N in the xy plane, 2 high with its tube
            for (const auto& [px, py] : {std::pair{-0.6, -0.85}, {-0.6, 0.85}, {0.6, -0.85}, {0.6, 0.85}})
            {
                form.path.emplace_back(static_cast<Float>(px), static_cast<Float>(py), Zero<Float>());
            }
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
