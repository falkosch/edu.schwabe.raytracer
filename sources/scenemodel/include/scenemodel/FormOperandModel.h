#pragma once

#include "FormModel.h"
#include "MaterialModel.h"
#include "PlacementModel.h"

#include <array>
#include <optional>

namespace scenemodel
{
    // An operand of a CSG form: a form placed in the CSG form's space, by its center or its bottom (the bottom of its
    // bounds, which a CSG form's may have off its origin). A CSG layer's repeats it on a grid: count copies along x, y
    // and z, spacing apart, around where the placement puts it (a CSG node's has one copy). Its surface may have a
    // material of its own (a death star's crater the cut sphere's), its form's operands too; without one it has the
    // material of the operand or the object around it
    struct FormOperandModel
    {
        FormModel form;
        PlacementModel placement;
        std::array<int, 3> count{1, 1, 1};
        Float3 spacing{};
        std::optional<MaterialModel> material{};

        // How many copies the grid has
        [[nodiscard]] ASizeT copies() const noexcept;

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const FormOperandModel& other) const noexcept;
    };
}

// a landscape's cuts have operands' solids: complete wherever a form is copied or compared
#include "LandscapeCutModel.h"
