#pragma once

#include "FormModel.h"

#include <raytracing/geometry/forms/Form.h>

#include <memory>

namespace scenemodel
{
    // The raytracer's form, its parameters brought into the range it takes; none for a mesh, which the resources hold,
    // for a CSG form whose operands aren't two solids (a disc, a mesh) or that nests too deep (csgDepth), and for a CSG
    // layer without positives or whose operands aren't finite solids (a plane too) or are too many (layerOperandCount,
    // operandBits). A CSG layer's operands each get a form of their own, as many as the copies on their grids.
    [[nodiscard]] std::unique_ptr<raytracer::Form> compileForm(const FormModel& model);

    // How deep CSG nodes nest in the form: 0 for any other form, 1 for one of two other forms; a CSG layer counts as
    // another form, its operands nest anew
    [[nodiscard]] ASizeT csgDepth(const FormModel& model) noexcept;

    // How many solids a CSG layer's grids make: its positives and cutouts, each copy counted
    [[nodiscard]] ASizeT layerOperandCount(const FormModel& model) noexcept;

    // How many bits of raytracer::SpanBound::operands the compiled form takes: one per CSG node, a CSG layer as many
    // as its index needs, of the operands within each other
    [[nodiscard]] ASizeT operandBits(const FormModel& model) noexcept;

    // How far above its origin the bottom of the compiled form lies when scaled (along y, before its rotation), which
    // the bottom anchor lifts it by: half its height, as forms and meshes are centered on their origin, but CSG forms
    // and layers, whose bounds are their operands'
    [[nodiscard]] Float bottomLift(const FormModel& model, const raytracer::Form& form, const Float3& scale) noexcept;
}
