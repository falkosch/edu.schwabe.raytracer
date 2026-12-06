#include "scenemodel/form_compilation.h"
#include "../stdafx.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/HexagonalPrism.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/Octahedron.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/QuarticSphere.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TriangularPrism.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/Wedge.h>
#include <raytracing/geometry/forms/csg/CSGLayer.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>

#include <algorithm>
#include <bit>
#include <optional>

namespace scenemodel
{
    using namespace raytracer;

    namespace
    {
        // The smallest radius and side of a form that needs one
        constexpr auto MinExtent = static_cast<Float>(1e-3);

        // A cone's two radii, of which one may be 0
        [[nodiscard]] Float bottomRadiusOf(const FormModel& model) noexcept
        {
            return max(model.bottomRadius, model.topRadius > Zero<Float>() ? Zero<Float>() : MinExtent);
        }

        [[nodiscard]] Float tubeRadiusOf(const FormModel& model, const Float maximum) noexcept
        {
            return clamp(model.tubeRadius, MinExtent, maximum);
        }

        [[nodiscard]] std::unique_ptr<Form> compilePyramid(const FormModel& model)
        {
            const auto top = max(Half<Float2>() * model.topSize, Zero<Float2>());
            const auto bottom = max(Half<Float2>() * model.bottomSize, Zero<Float2>());
            // a side that is 0 at both ends gets some at the bottom
            return std::make_unique<TruncatedPyramid>(
                select(top > Zero<Float2>(), bottom, max(bottom, Float2(MinExtent))), top
            );
        }

        // Where an operand's placement puts its form
        [[nodiscard]] TransformInfo operandTransform(const FormOperandModel& operand, const Form& form) noexcept
        {
            const auto& placement = operand.placement;
            TransformInfo transform;
            transform.scale = placement.scale;
            transform.rotation = placement.rotation;
            transform.translation = placement.translation;
            if (placement.anchor == Anchor::Bottom && !form.isInfinite())
            {
                transform.translation +=
                    Float3(Zero<Float>(), bottomLift(operand.form, form, placement.scale), Zero<Float>());
            }
            return transform;
        }

        // A CSG form's operand, placed as the model says; none where its form isn't a solid
        [[nodiscard]] std::optional<CSGOperand> compileOperand(const FormOperandModel& operand)
        {
            std::unique_ptr<const Form> form = compileForm(operand.form);
            if (!form || !form->isSolid())
            {
                return std::nullopt;
            }
            const auto transform = operandTransform(operand, *form);
            return CSGOperand(std::move(form), transform);
        }

        // The copies of a CSG layer's operand on its grid, each with a form of its own; false where its form isn't a
        // finite solid
        [[nodiscard]] bool compileCopies(
            const FormOperandModel& operand, const bool cutout, std::vector<CSGLayerOperand>& operandsOut
        )
        {
            const auto& [nx, ny, nz] = operand.count;
            const auto counts = Float3(static_cast<Float>(std::max(nx, 1)), static_cast<Float>(std::max(ny, 1)),
                                       static_cast<Float>(std::max(nz, 1)));
            // the copies around the placement's translation
            const auto first = -Half<Float3>() * (counts - One<Float3>()) * operand.spacing;
            for (auto i = 0; i < std::max(nx, 1); ++i)
            {
                for (auto j = 0; j < std::max(ny, 1); ++j)
                {
                    for (auto k = 0; k < std::max(nz, 1); ++k)
                    {
                        std::unique_ptr<const Form> form = compileForm(operand.form);
                        if (!form || !form->isSolid() || form->isInfinite())
                        {
                            return false;
                        }
                        auto transform = operandTransform(operand, *form);
                        transform.translation +=
                            first + Float3(static_cast<Float>(i), static_cast<Float>(j), static_cast<Float>(k))
                                * operand.spacing;
                        operandsOut.emplace_back(std::move(form), transform, cutout);
                    }
                }
            }
            return true;
        }

        [[nodiscard]] std::unique_ptr<Form> compileLayer(const FormModel& model)
        {
            const auto count = layerOperandCount(model);
            if (model.operands.empty() || count > FormModel::MaxLayerOperands
                || operandBits(model) > SpanBound::OperandBits)
            {
                return nullptr;
            }
            std::vector<CSGLayerOperand> operands;
            operands.reserve(count);
            for (const auto cutout : {false, true})
            {
                for (const auto& operand : cutout ? model.cutouts : model.operands)
                {
                    if (!compileCopies(operand, cutout, operands))
                    {
                        return nullptr;
                    }
                }
            }
            return std::make_unique<CSGLayer>(std::move(operands));
        }

        [[nodiscard]] std::unique_ptr<Form> compileCSG(const FormModel& model)
        {
            if (model.operands.size() != Two<ASizeT>() || csgDepth(model) > CSGNode::MaxDepth
                || operandBits(model) > SpanBound::OperandBits)
            {
                return nullptr;
            }
            auto first = compileOperand(model.operands.front());
            auto second = compileOperand(model.operands.back());
            if (!first || !second)
            {
                return nullptr;
            }
            return std::make_unique<CSGNode>(model.operation, std::move(*first), std::move(*second));
        }
    }

    ASizeT csgDepth(const FormModel& model) noexcept
    {
        if (model.kind != FormKind::CSG)
        {
            return Zero<ASizeT>();
        }
        auto depth = Zero<ASizeT>();
        for (const auto& operand : model.operands)
        {
            depth = std::max(depth, csgDepth(operand.form));
        }
        return depth + One<ASizeT>();
    }

    ASizeT layerOperandCount(const FormModel& model) noexcept
    {
        auto count = Zero<ASizeT>();
        if (model.kind == FormKind::CSGLayer)
        {
            for (const auto* operands : {&model.operands, &model.cutouts})
            {
                for (const auto& operand : *operands)
                {
                    count += operand.copies();
                }
            }
        }
        return count;
    }

    ASizeT operandBits(const FormModel& model) noexcept
    {
        auto inner = Zero<ASizeT>();
        for (const auto* operands : {&model.operands, &model.cutouts})
        {
            for (const auto& operand : *operands)
            {
                inner = std::max(inner, operandBits(operand.form));
            }
        }
        switch (model.kind)
        {
        case FormKind::CSG:
            return One<ASizeT>() + inner;
        case FormKind::CSGLayer:
            {
                const auto count = layerOperandCount(model);
                return (count > One<ASizeT>() ? static_cast<ASizeT>(std::bit_width(count - One<ASizeT>()))
                                              : Zero<ASizeT>()) + inner;
            }
        default:
            return Zero<ASizeT>();
        }
    }

    Float bottomLift(const FormModel& model, const Form& form, const Float3& scale) noexcept
    {
        const auto& bounds = form.getBounding();
        return model.kind == FormKind::CSG || model.kind == FormKind::CSGLayer ? -y(scale) * y(bounds.minimum)
                                           : Half<Float>() * y(scale) * y(extents(bounds));
    }

    std::unique_ptr<Form> compileForm(const FormModel& model)
    {
        switch (model.kind)
        {
        case FormKind::Sphere:
            return std::make_unique<Sphere>();
        case FormKind::Box:
            return std::make_unique<Box>(model.boxMapping);
        case FormKind::Plane:
            return std::make_unique<Plane>();
        case FormKind::Disc:
            return std::make_unique<Disc>();
        case FormKind::Cylinder:
            return std::make_unique<CappedCone>(One<Float>(), One<Float>());
        case FormKind::Cone:
            return std::make_unique<CappedCone>(bottomRadiusOf(model), max(model.topRadius, Zero<Float>()));
        case FormKind::Capsule:
            {
                const auto radius = clamp(model.radius, MinExtent, One<Float>());
                return std::make_unique<RoundCone>(radius, radius);
            }
        case FormKind::RoundCone:
            return std::make_unique<RoundCone>(
                min(bottomRadiusOf(model), One<Float>()), clamp(model.topRadius, Zero<Float>(), One<Float>())
            );
        case FormKind::RoundBox:
            {
                const auto halfExtents = max(Half<Float3>() * model.size, Float3(MinExtent));
                return std::make_unique<RoundBox>(halfExtents, clamp(model.rounding, Zero<Float>(), min(halfExtents)));
            }
        case FormKind::RoundedCylinder:
            {
                const auto radius = max(model.radius, MinExtent);
                return std::make_unique<RoundedCylinder>(
                    radius, clamp(model.rounding, Zero<Float>(), min(radius, One<Float>()))
                );
            }
        case FormKind::Torus:
            return std::make_unique<Torus>(tubeRadiusOf(model, Half<Float>()));
        case FormKind::CappedTorus:
            return std::make_unique<CappedTorus>(
                tubeRadiusOf(model, Half<Float>()),
                clamp(model.angle, Zero<Float>(), static_cast<Float>(360)) * Pi<Float>() / static_cast<Float>(360)
            );
        case FormKind::Link:
            {
                const auto halfWidth =
                    clamp(Half<Float>() * model.width, static_cast<Float>(4) * MinExtent, One<Float>());
                return std::make_unique<Link>(halfWidth, tubeRadiusOf(model, Half<Float>() * halfWidth));
            }
        case FormKind::Pyramid:
            return compilePyramid(model);
        case FormKind::Wedge:
            return std::make_unique<Wedge>();
        case FormKind::TriangularPrism:
            return std::make_unique<TriangularPrism>();
        case FormKind::HexagonalPrism:
            return std::make_unique<HexagonalPrism>();
        case FormKind::Octahedron:
            return std::make_unique<Octahedron>();
        case FormKind::QuarticSphere:
            return std::make_unique<QuarticSphere>();
        case FormKind::Goursat:
            return std::make_unique<Goursat>(
                clamp(model.hollowness, Float{Goursat::MinHollowness}, Float{Goursat::MaxHollowness})
            );
        case FormKind::CSG:
            return compileCSG(model);
        case FormKind::CSGLayer:
            return compileLayer(model);
        case FormKind::Mesh:
            break;
        }
        return nullptr;
    }
}
