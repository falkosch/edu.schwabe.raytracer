#pragma once

#include "CutShape.h"
#include "FormOperandModel.h"

#include <vectorization.h>

#include <string>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // What is taken out of a landscape: a cellar, a tunnel, the pit of a house built into a slope. In the landscape's
    // own space (y from its sea up), but for the objects, which stand where they stand in the scene
    struct LandscapeCutModel
    {
        CutShape shape{CutShape::Solid};

        // Solid: a finite solid as a CSG layer's cutout is one, repeated on its grid too. Its material is that of the
        // walls the cut leaves, for both shapes; without one they have the ground's
        FormOperandModel solid;

        // Objects: the cut is the upright box around all objects of these names together (around the corners of their
        // forms' boxes), turned as they fill it best, and follows them. Not for objects without bounds and other
        // landscapes, nor in the form of a CSG form's operand or a fog, which stand in no scene
        std::vector<std::string> objects;

        // Objects: how far the box reaches beyond them to all sides
        Float margin{};

        [[nodiscard]] bool operator==(const LandscapeCutModel& other) const noexcept;
    };
}
