#include "scenemodel/form_compilation.h"
#include "../stdafx.h"

#include "scenemodel/landscape_compilation.h"
#include "scenemodel/light_compilation.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/Lathe.h>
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
#include <raytracing/geometry/forms/form_facets.h>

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

        // The operand's material, where it has one, and nextMaterial past it
        [[nodiscard]] UInt_32 numberMaterial(const FormOperandModel& operand, UInt_32& nextMaterial) noexcept
        {
            return operand.material ? nextMaterial++ : Zero<UInt_32>();
        }

        // Where an operand's placement puts its form
        [[nodiscard]] TransformInfo operandTransform(const FormOperandModel& operand, const Form& form)
        {
            const auto& placement = operand.placement;
            TransformInfo transform;
            transform.scale = fittedScale(operand.form, form, placement.scale);
            transform.rotation = placement.rotation;
            transform.translation = placement.translation;
            if (placement.anchor != Anchor::Center && !form.isInfinite())
            {
                transform.translation +=
                    Float3(Zero<Float>(), bottomLift(operand.form, form, transform.scale), Zero<Float>());
            }
            return transform;
        }

        // The closed mesh an operand names, null where there is none
        [[nodiscard]] const Mesh* operandMesh(const FormOperandModel& operand, const MeshLookup& meshes)
        {
            const auto* mesh = meshes ? meshes(operand.form) : nullptr;
            return mesh && mesh->isSolid() ? mesh : nullptr;
        }

        // A CSG form's operand, placed as the model says; none where its form isn't a solid
        [[nodiscard]] std::optional<CSGOperand>
        compileOperand(const FormOperandModel& operand, const MeshLookup& meshes, UInt_32& nextMaterial)
        {
            const auto material = numberMaterial(operand, nextMaterial);
            if (isMesh(operand.form))
            {
                const auto* mesh = operandMesh(operand, meshes);
                if (!mesh)
                {
                    return std::nullopt;
                }
                CSGOperand borrowing(mesh, operandTransform(operand, *mesh));
                borrowing.setMaterial(material);
                return borrowing;
            }
            std::unique_ptr<const Form> form = compileForm(operand.form, meshes, nextMaterial);
            if (!form || !form->isSolid())
            {
                return std::nullopt;
            }
            const auto transform = operandTransform(operand, *form);
            CSGOperand owning(std::move(form), transform);
            owning.setMaterial(material);
            return owning;
        }

        // The copies of a CSG layer's operand on its grid, each with a form of its own (a mesh borrowed); false where
        // its form isn't a finite solid
        [[nodiscard]] bool compileCopies(
            const FormOperandModel& operand, const bool cutout, const MeshLookup& meshes, UInt_32& nextMaterial,
            std::vector<CSGLayerOperand>& operandsOut
        )
        {
            const auto material = numberMaterial(operand, nextMaterial);
            // each copy's form numbers its materials alike
            const auto formMaterial = nextMaterial;
            const auto* mesh = isMesh(operand.form) ? operandMesh(operand, meshes) : nullptr;
            if (isMesh(operand.form) && !mesh)
            {
                return false;
            }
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
                        const auto at =
                            first + Float3(static_cast<Float>(i), static_cast<Float>(j), static_cast<Float>(k))
                                * operand.spacing;
                        if (mesh)
                        {
                            auto transform = operandTransform(operand, *mesh);
                            transform.translation += at;
                            operandsOut.emplace_back(mesh, transform, cutout).setMaterial(material);
                            continue;
                        }
                        nextMaterial = formMaterial;
                        std::unique_ptr<const Form> form = compileForm(operand.form, meshes, nextMaterial);
                        if (!form || !form->isSolid() || form->isInfinite())
                        {
                            return false;
                        }
                        auto transform = operandTransform(operand, *form);
                        transform.translation += at;
                        operandsOut.emplace_back(std::move(form), transform, cutout).setMaterial(material);
                    }
                }
            }
            return true;
        }

        // A tube along a path: a layer of capsules between its points, each the canonical one (spheres of its radius
        // at -1 + radius and 1 - radius) scaled to the segment's half length plus the tube's radius, turned along the
        // segment and moved to its middle
        [[nodiscard]] std::unique_ptr<Form> compileTubePath(const FormModel& model)
        {
            if (model.path.size() < Two<ASizeT>() || model.path.size() > FormModel::MaxPathPoints)
            {
                return nullptr;
            }
            const auto radius = max(model.tubeRadius, MinExtent);
            std::vector<CSGLayerOperand> operands;
            operands.reserve(model.path.size() - One<ASizeT>());
            for (auto index = One<ASizeT>(); index < model.path.size(); ++index)
            {
                const auto from = zeroW(convert<Float4>(model.path[index - One<ASizeT>()]));
                const auto to = zeroW(convert<Float4>(model.path[index]));
                const auto along = to - from;
                const auto length = length3(along);
                const auto scale = Half<Float>() * length + radius;
                TransformInfo transform;
                transform.scale = Float3(scale);
                transform.translation = convert<Float3>(Half<Float4>() * (from + to));
                // two points at one place: a sphere
                if (length > Zero<Float>())
                {
                    const auto axis = along / Float4(length);
                    const auto across = vectorization::abs(y(axis)) < static_cast<Float>(0.9) ? OneY<Float4>()
                                                                                             : OneX<Float4>();
                    transform.rotation = frameRotation(axis, normalize3(cross3(axis, across)));
                }
                const auto capsuleRadius = min(radius / scale, One<Float>());
                operands.emplace_back(std::make_unique<RoundCone>(capsuleRadius, capsuleRadius), transform, false);
            }
            return std::make_unique<CSGLayer>(std::move(operands));
        }

        [[nodiscard]] std::unique_ptr<Form>
        compileLayer(const FormModel& model, const MeshLookup& meshes, UInt_32& nextMaterial)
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
                    if (!compileCopies(operand, cutout, meshes, nextMaterial, operands))
                    {
                        return nullptr;
                    }
                }
            }
            return std::make_unique<CSGLayer>(std::move(operands));
        }

        [[nodiscard]] std::unique_ptr<Form>
        compileCSG(const FormModel& model, const MeshLookup& meshes, UInt_32& nextMaterial)
        {
            if (model.operands.size() != Two<ASizeT>() || csgDepth(model) > CSGNode::MaxDepth
                || operandBits(model) > SpanBound::OperandBits)
            {
                return nullptr;
            }
            auto first = compileOperand(model.operands.front(), meshes, nextMaterial);
            auto second = compileOperand(model.operands.back(), meshes, nextMaterial);
            if (!first || !second)
            {
                return nullptr;
            }
            return std::make_unique<CSGNode>(model.operation, std::move(*first), std::move(*second));
        }
    }

    namespace
    {
        // A CSG layer of the operands: a landscape's cuts as one form
        [[nodiscard]] FormModel layerOf(const std::vector<FormOperandModel>& operands)
        {
            FormModel layer;
            layer.kind = FormKind::CSGLayer;
            layer.operands = operands;
            return layer;
        }
    }

    std::unique_ptr<CutMesh> compileCuts(
        const Mesh& ground, const std::vector<FormOperandModel>& cuts, const MeshLookup& meshes, UInt_32& nextMaterial
    )
    {
        const auto model = layerOf(cuts);
        // (the difference of the two takes a bit of its own)
        if (cuts.empty() || !ground.isSolid() || operandBits(model) >= SpanBound::OperandBits)
        {
            return nullptr;
        }
        auto layer = compileLayer(model, meshes, nextMaterial);
        if (!layer)
        {
            return nullptr;
        }
        return std::make_unique<CutMesh>(
            &ground, std::unique_ptr<const CSGLayer>(static_cast<const CSGLayer*>(layer.release()))
        );
    }

    std::vector<MaterialModel> cutMaterials(const std::vector<FormOperandModel>& cuts)
    {
        return operandMaterials(layerOf(cuts));
    }

    bool sameCuts(const std::vector<FormOperandModel>& a, const std::vector<FormOperandModel>& b)
    {
        return sameShape(layerOf(a), layerOf(b));
    }

    ASizeT csgDepth(const FormModel& model) noexcept
    {
        if (isCutLandscape(model))
        {
            return One<ASizeT>();
        }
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
        if (model.kind == FormKind::Landscape)
        {
            for (const auto& cut : model.landscape.cuts)
            {
                count += cut.shape == CutShape::Solid ? cut.solid.copies() : One<ASizeT>();
            }
        }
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
        const auto indexBits = [](const ASizeT count)
        {
            return count > One<ASizeT>() ? static_cast<ASizeT>(std::bit_width(count - One<ASizeT>())) : Zero<ASizeT>();
        };
        switch (model.kind)
        {
        case FormKind::CSG:
            return One<ASizeT>() + inner;
        case FormKind::CSGLayer:
            return indexBits(layerOperandCount(model)) + inner;
        case FormKind::Landscape:
            {
                if (model.landscape.cuts.empty())
                {
                    return Zero<ASizeT>();
                }
                auto ofCuts = Zero<ASizeT>();
                for (const auto& cut : model.landscape.cuts)
                {
                    ofCuts = std::max(ofCuts, operandBits(cut.solid.form));
                }
                return One<ASizeT>() + indexBits(layerOperandCount(model)) + ofCuts;
            }
        case FormKind::TubePath:
            {
                // its segments are a layer's operands
                const auto count = model.path.size() > One<ASizeT>() ? model.path.size() - One<ASizeT>()
                                                                     : Zero<ASizeT>();
                return count > One<ASizeT>() ? static_cast<ASizeT>(std::bit_width(count - One<ASizeT>()))
                                             : Zero<ASizeT>();
            }
        default:
            return Zero<ASizeT>();
        }
    }

    namespace
    {
        // Whether the form is an intersection, or has one among its operands: its bounds may reach beyond it
        [[nodiscard]] bool hasIntersection(const Form& form) noexcept
        {
            if (const auto* const node = dynamic_cast<const raytracer::CSGNode*>(&form))
            {
                return node->getOperation() == raytracer::CSGOperation::Intersection
                    || hasIntersection(node->getFirst().getForm()) || hasIntersection(node->getSecond().getForm());
            }
            if (const auto* const layer = dynamic_cast<const raytracer::CSGLayer*>(&form))
            {
                return std::ranges::any_of(layer->getOperands(), [](const raytracer::CSGLayerOperand& operand)
                {
                    return hasIntersection(operand.getForm());
                });
            }
            return false;
        }
    }

    Float bottomLift(const FormModel& model, const Form& form, const Float3& scale)
    {
        if (isGenerated(model))
        {
            return Zero<Float>();
        }
        const auto& bounds = form.getBounding();
        if ((model.kind == FormKind::CSG || model.kind == FormKind::CSGLayer) && hasIntersection(form))
        {
            // (no facets: more operands than csgFacets takes, or nothing left of the form)
            auto lowest = Float4(Infinity<Float>());
            for (const auto& facet : raytracer::formFacets(form, BottomDetail))
            {
                lowest = min(lowest, min(facet.v0, min(facet.v1, facet.v2)));
            }
            if (y(lowest) < Infinity<Float>())
            {
                return -y(scale) * max(y(lowest), y(bounds.minimum));
            }
        }
        return model.kind == FormKind::CSG || model.kind == FormKind::CSGLayer || model.kind == FormKind::Lathe
                || model.kind == FormKind::TubePath
            ? -y(scale) * y(bounds.minimum)
            : Half<Float>() * y(scale) * y(extents(bounds));
    }

    Float3 fittedScale(const FormModel& model, const Form& form, const Float3& scale) noexcept
    {
        if (model.kind != FormKind::Mesh || !(model.fit > Zero<Float>()))
        {
            return scale;
        }
        const auto largest = max3(extents(form.getBounding()));
        return largest > Zero<Float>() ? scale * Float3(model.fit / largest) : scale;
    }

    std::vector<MaterialModel> operandMaterials(const FormModel& model)
    {
        std::vector<MaterialModel> materials;
        if (isCutLandscape(model))
        {
            return cutMaterials(landscapeCuts(model.landscape));
        }
        if (model.kind != FormKind::CSG && model.kind != FormKind::CSGLayer)
        {
            return materials;
        }
        for (const auto* operands : {&model.operands, &model.cutouts})
        {
            // a node has no cutouts
            if (operands == &model.cutouts && model.kind != FormKind::CSGLayer)
            {
                continue;
            }
            for (const auto& operand : *operands)
            {
                if (operand.material)
                {
                    materials.push_back(*operand.material);
                }
                for (auto& inner : operandMaterials(operand.form))
                {
                    materials.push_back(std::move(inner));
                }
            }
        }
        return materials;
    }

    bool isMesh(const FormModel& model) noexcept
    {
        return model.kind == FormKind::Mesh || (isGenerated(model) && !isCutLandscape(model));
    }

    bool isGenerated(const FormModel& model) noexcept
    {
        return model.kind == FormKind::Landscape || model.kind == FormKind::Tree;
    }

    bool isCutLandscape(const FormModel& model) noexcept
    {
        return model.kind == FormKind::Landscape
            && std::ranges::find(model.landscape.cuts, CutShape::Solid, &LandscapeCutModel::shape)
                != model.landscape.cuts.end();
    }

    bool isCSG(const FormModel& model) noexcept
    {
        return model.kind == FormKind::CSG || model.kind == FormKind::CSGLayer || model.kind == FormKind::TubePath
            || isCutLandscape(model);
    }

    std::unique_ptr<Form> compileForm(const FormModel& model, const MeshLookup& meshes)
    {
        auto nextMaterial = One<UInt_32>();
        return compileForm(model, meshes, nextMaterial);
    }

    std::unique_ptr<Form> compileForm(const FormModel& model, const MeshLookup& meshes, UInt_32& nextMaterial)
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
        case FormKind::Lathe:
            return std::make_unique<Lathe>(
                model.profile, clamp(model.smoothing, Zero<Float>(), static_cast<Float>(180)) * Pi<Float>()
                    / static_cast<Float>(180)
            );
        case FormKind::CSG:
            return compileCSG(model, meshes, nextMaterial);
        case FormKind::CSGLayer:
            return compileLayer(model, meshes, nextMaterial);
        case FormKind::TubePath:
            return compileTubePath(model);
        case FormKind::Landscape:
            if (isCutLandscape(model))
            {
                const auto* const ground = meshes ? meshes(model) : nullptr;
                return ground ? compileCuts(*ground, landscapeCuts(model.landscape), meshes, nextMaterial) : nullptr;
            }
            break;
        case FormKind::Mesh:
        case FormKind::Tree:
            break;
        }
        return nullptr;
    }
}
