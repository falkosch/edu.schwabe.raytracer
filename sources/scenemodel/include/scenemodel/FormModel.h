#pragma once

#include "FormKind.h"
#include "LandscapeModel.h"
#include "TreeModel.h"

#include <raytracing/geometry/forms/BoxTextureMapping.h>
#include <raytracing/geometry/forms/csg/CSGOperation.h>

#include <vectorization.h>

#include <string>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    struct FormOperandModel;

    // The form of an object, of the size FormKind tells; the placement scales it. The parameters are the proportions a
    // scale can't give it; those that don't fit together (a rounding larger than the box) are taken as far as they do
    struct FormModel
    {
        FormKind kind{FormKind::Sphere};

        // Box: how its faces map textures
        raytracer::BoxTextureMapping boxMapping{raytracer::BoxTextureMapping::PerFace};

        // Mesh: the file in data/meshes, without .off, or an OBJ or glTF file's name with its .obj, .gltf or .glb (with
        // texture coordinates, normals and materials of its own: ObjectModel::meshMaterials), and the size its largest
        // extent is scaled to (before the placement's scale); 0 keeps the mesh's own size (meshes load with their
        // smallest extent as 1)
        std::string mesh;
        Float fit{};

        // Cone and round cone: the radii at the two ends (a round cone's ends are spheres, their radii at most 1)
        Float bottomRadius{static_cast<Float>(0.6)};
        Float topRadius{static_cast<Float>(0.3)};

        // Capsule (at most 1) and rounded cylinder
        Float radius{Half<Float>()};

        // Round box and rounded cylinder: the radius of the edges, at most half the smallest side
        Float rounding{static_cast<Float>(0.2)};

        // Round box: the whole sides along x, y and z, with the rounding
        Float3 size{Two<Float3>()};

        // Torus, capped torus and link: the tube's radius, at most 0.5 (a link's a quarter of its width). Tube path:
        // its radius, above 0
        Float tubeRadius{static_cast<Float>(0.25)};

        // Capped torus: how far around it goes, in degrees between its ends' centers
        Float angle{static_cast<Float>(270)};

        // Link: its whole width along z, at most 2 (its length)
        Float width{One<Float>()};

        // Goursat: from -1 (round) over 0 (the quartic sphere), 0.37 (hollow inside) and 0.41 (a hole in each face) to
        // 0.5 (eight parts) and 0.9
        Float hollowness{static_cast<Float>(0.45)};

        // Pyramid: the whole sides along x and z
        Float2 bottomSize{Two<Float2>()};
        Float2 topSize{};

        // Lathe: the profile's points (radius, height), turned around the y axis, in the form's space (up the axis from
        // -1 to 1, as the other forms are), at most raytracer::Lathe::MaxPoints; and the largest turn of the profile at
        // a point, in degrees, across which its normals are smoothed
        std::vector<Float2> profile;
        Float smoothing{};

        // Tube path: the points the tube runs along, in the form's space, from 2 to MaxPathPoints
        std::vector<Float3> path;

        // Landscape
        LandscapeModel landscape;

        // Tree
        TreeModel tree;

        // CSG: the operation, and its two operands (solids: not a disc; a mesh where it is closed), the first the one a
        // difference keeps; of CSG forms nested at most raytracer::CSGNode::MaxDepth deep
        raytracer::CSGOperation operation{raytracer::CSGOperation::Difference};
        std::vector<FormOperandModel> operands;

        // CSG layer: its positive solids are the operands, the solids it takes away from them these (finite solids: not
        // a plane or a disc; closed meshes), each repeated on its grid; up to MaxLayerOperands in all
        std::vector<FormOperandModel> cutouts;

        // A tube path's most points: its segments are the solids of a raytracer's CSG layer, and a form light's facets
        // come from up to 64 of them
        static constexpr ASizeT MaxPathPoints = 65;

        // A CSG layer's most solids, its copies on the grids counted
        static constexpr ASizeT MaxLayerOperands = ASizeT{1} << 20;

        // The form as a scene file names it without parameters: each kind with proportions that show what it is
        [[nodiscard]] static FormModel of(FormKind kind);

        // Compares every member (Float2's and Float3's == yield a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const FormModel& other) const noexcept;
    };
}

namespace scenemodel
{
    // Whether two lathe profiles have the same points (Float2's == yields a mask per component)
    [[nodiscard]] bool sameProfile(const std::vector<Float2>& a, const std::vector<Float2>& b) noexcept;

    // Whether two tube paths have the same points
    [[nodiscard]] bool samePath(const std::vector<Float3>& a, const std::vector<Float3>& b) noexcept;

    // Whether two forms are the same but for what their operands' materials are (FormOperandModel::material, nested
    // ones too), which changes in place; which operands have one is the form's (the compiled form numbers them)
    [[nodiscard]] bool sameShape(const FormModel& a, const FormModel& b);
}

// the operands' type, complete wherever a form model is copied or compared
#include "FormOperandModel.h"
