#pragma once

#include "FormModel.h"

#include <raytracing/geometry/forms/Form.h>
#include <raytracing/geometry/forms/csg/CutMesh.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace scenemodel
{
    // The meshes of the forms that isMesh tells, as the resources hold them: those of data/meshes by their names
    // (FormModel::mesh), the landscapes and the trees; null where a file doesn't load
    using MeshLookup = std::function<const raytracer::Mesh*(const FormModel& form)>;

    // Whether the form is a mesh that the resources hold: a file's, a landscape without cuts or a tree
    [[nodiscard]] bool isMesh(const FormModel& model) noexcept;

    // Whether a seed generates it: a landscape or a tree, which change in place and stand by their origin
    [[nodiscard]] bool isGenerated(const FormModel& model) noexcept;

    // Whether the form is a landscape with cuts of its own (without a scene, where a cut around objects has none)
    [[nodiscard]] bool isCutLandscape(const FormModel& model) noexcept;

    // Whether the raytracer's form is a CSG form: a combination, a layer, a tube along a path, a landscape with cuts
    [[nodiscard]] bool isCSG(const FormModel& model) noexcept;

    // The raytracer's form, its parameters brought into the range it takes; none for a mesh (isMesh), and
    // for a CSG form whose operands aren't two solids (a disc, a mesh that isn't closed) or that nests too deep
    // (csgDepth), and for a CSG layer without positives or whose operands aren't finite solids (a plane too) or are too
    // many (layerOperandCount, operandBits). A CSG layer's operands each get a form of their own, as many as the copies
    // on their grids, but meshes: CSG forms borrow those from meshes (closed ones, raytracer::Mesh::isClosed), fitted
    // to their size as objects are; without meshes, an operand that is a mesh doesn't compile. The operands with a
    // material of their own name it by its place in operandMaterials (from 1, raytracer::FacetIntersection::material),
    // a layer's copies all the same.
    [[nodiscard]] std::unique_ptr<raytracer::Form>
    compileForm(const FormModel& model, const MeshLookup& meshes = nullptr);

    // compileForm, its first operand with a material of its own (or its form's first) naming nextMaterial, which then
    // names the next material after the form's: for the forms of CSG forms' operands
    [[nodiscard]] std::unique_ptr<raytracer::Form>
    compileForm(const FormModel& model, const MeshLookup& meshes, UInt_32& nextMaterial);

    // A landscape's mesh, borrowed, without the cuts (landscapeCuts), which name their materials (cutMaterials) from
    // nextMaterial on; none without cuts, where one of them isn't a finite solid and where they are too many for a
    // CSG layer
    [[nodiscard]] std::unique_ptr<raytracer::CutMesh> compileCuts(
        const raytracer::Mesh& ground, const std::vector<FormOperandModel>& cuts, const MeshLookup& meshes,
        UInt_32& nextMaterial
    );

    // The materials of a landscape's cuts, as compileCuts numbers them
    [[nodiscard]] std::vector<MaterialModel> cutMaterials(const std::vector<FormOperandModel>& cuts);

    // Whether two landscapes' cuts take the same solids away, whatever the materials of their walls
    [[nodiscard]] bool sameCuts(const std::vector<FormOperandModel>& a, const std::vector<FormOperandModel>& b);

    // The materials of a CSG form's or layer's operands that have one, of the operands' forms too, as compileForm
    // numbers them: an operand before its form's operands, a node's first operand before its second, a layer's
    // positives before its cutouts; those of a landscape's cuts (cutMaterials); none for the other forms
    [[nodiscard]] std::vector<MaterialModel> operandMaterials(const FormModel& model);

    // The scale of a form placed by that scale: a mesh's fitted to its size (FormModel::fit), its largest extent the
    // size before the scale; the scale itself for other forms and a mesh without a size
    [[nodiscard]] Float3 fittedScale(const FormModel& model, const raytracer::Form& form, const Float3& scale) noexcept;

    // How deep CSG nodes nest in the form: 0 for any other form, 1 for one of two other forms; a CSG layer counts as
    // another form, its operands nest anew, and a landscape with cuts as a node of two
    [[nodiscard]] ASizeT csgDepth(const FormModel& model) noexcept;

    // How many solids a CSG layer's grids make: its positives and cutouts, each copy counted; a landscape's cuts (one
    // around objects as one)
    [[nodiscard]] ASizeT layerOperandCount(const FormModel& model) noexcept;

    // How many bits of raytracer::SpanBound::operands the compiled form takes: one per CSG node, a CSG layer as many
    // as its index needs, of the operands within each other
    [[nodiscard]] ASizeT operandBits(const FormModel& model) noexcept;

    // How far above its origin the bottom of the compiled form lies when scaled (along y, before its rotation), which
    // the bottom anchor lifts it by: half its height, as forms and meshes are centered on their origin, but CSG forms
    // and layers, whose bounds are their operands', and lathes, whose bounds are their profiles'. A CSG form with an
    // intersection in it stands on the lowest point of its surface's facets (BottomDetail steps around): the bounds
    // of an intersection are the overlap of its operands' boxes, which a lens of two spheres doesn't reach. None for a
    // landscape: it stands by its sea level, whatever the anchor (its clearings follow what stands on it, and would
    // move it with its lowest ground), nor for a tree, whose origin is where it leaves the ground.
    [[nodiscard]] Float bottomLift(const FormModel& model, const raytracer::Form& form, const Float3& scale);

    // The steps around a CSG form whose facets tell where its bottom is
    inline constexpr ASizeT BottomDetail = 48;
}
