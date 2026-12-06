#pragma once

#include "FormModel.h"
#include "PlacementModel.h"

#include <array>

namespace scenemodel
{
    // An operand of a CSG form: a form placed in the CSG form's space, by its center or its bottom (the bottom of its
    // bounds, which a CSG form's may have off its origin). A CSG layer's repeats it on a grid: count copies along x, y
    // and z, spacing apart, around where the placement puts it (a CSG node's has one copy)
    struct FormOperandModel
    {
        FormModel form;
        PlacementModel placement;
        std::array<int, 3> count{1, 1, 1};
        Float3 spacing{};

        // How many copies the grid has
        [[nodiscard]] ASizeT copies() const noexcept;

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const FormOperandModel& other) const noexcept;
    };
}
