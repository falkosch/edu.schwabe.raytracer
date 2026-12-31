#include "form_name.h"
#include "stdafx.h"

#include <format>

namespace raytracerui
{
    using namespace scenemodel;
    using raytracer::BoxTextureMapping;

    namespace
    {
        // "sphere minus sphere", "union of torus and box", "intersection of sphere and plane"
        [[nodiscard]] std::string csgName(const FormModel& form)
        {
            if (form.operands.size() != Two<ASizeT>())
            {
                return "CSG";
            }
            const auto first = formName(form.operands.front().form);
            const auto second = formName(form.operands.back().form);
            switch (form.operation)
            {
            case raytracer::CSGOperation::Union: return "union of " + first + " and " + second;
            case raytracer::CSGOperation::Intersection: return "intersection of " + first + " and " + second;
            case raytracer::CSGOperation::Difference: return first + " minus " + second;
            }
            return "CSG";
        }

        // "cylinder", "16 x cylinder", "box + 16 x cylinder", "3 solids"
        [[nodiscard]] std::string solidsName(const std::vector<FormOperandModel>& operands)
        {
            if (operands.size() > Two<ASizeT>())
            {
                auto count = Zero<ASizeT>();
                for (const auto& operand : operands)
                {
                    count += operand.copies();
                }
                return std::format("{} solids", count);
            }
            std::string name;
            for (const auto& operand : operands)
            {
                name += (name.empty() ? "" : " + ")
                    + (operand.copies() > One<ASizeT>() ? std::format("{} x ", operand.copies()) : std::string{})
                    + formName(operand.form);
            }
            return name;
        }

        // "box minus 16 x cylinder", "union of 3 solids"
        [[nodiscard]] std::string layerName(const FormModel& form)
        {
            if (form.operands.empty())
            {
                return "empty CSG layer";
            }
            return form.cutouts.empty() ? "union of " + solidsName(form.operands)
                                        : solidsName(form.operands) + " minus " + solidsName(form.cutouts);
        }
    }

    std::string formName(const FormModel& form)
    {
        switch (form.kind)
        {
        case FormKind::Sphere: return "sphere";
        case FormKind::Box: return form.boxMapping == BoxTextureMapping::Spherical ? "box, spherical mapping" : "box";
        case FormKind::Plane: return "plane";
        case FormKind::Disc: return "disc";
        case FormKind::Cylinder: return "cylinder";
        case FormKind::Cone: return "cone";
        case FormKind::Capsule: return "capsule";
        case FormKind::RoundCone: return "round cone";
        case FormKind::RoundBox: return "round box";
        case FormKind::RoundedCylinder: return "rounded cylinder";
        case FormKind::Torus: return "torus";
        case FormKind::CappedTorus: return "capped torus";
        case FormKind::Link: return "link";
        case FormKind::Pyramid: return "pyramid";
        case FormKind::Wedge: return "wedge";
        case FormKind::TriangularPrism: return "triangular prism";
        case FormKind::HexagonalPrism: return "hexagonal prism";
        case FormKind::Octahedron: return "octahedron";
        case FormKind::QuarticSphere: return "quartic sphere";
        case FormKind::Goursat: return "Goursat surface";
        case FormKind::Lathe: return std::format("lathe of {} points", form.profile.size());
        case FormKind::TubePath: return std::format("tube along {} points", form.path.size());
        case FormKind::Landscape: return "landscape";
        case FormKind::Tree: return "tree";
        case FormKind::Mesh:
            return form.fit > Zero<Float>() ? std::format("mesh {}, fitted to {:g}", form.mesh, form.fit)
                                             : "mesh " + form.mesh;
        case FormKind::CSG:
            return csgName(form);
        case FormKind::CSGLayer:
            return layerName(form);
        }
        return {};
    }
}
