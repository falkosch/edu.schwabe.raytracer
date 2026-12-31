#pragma once

#include "ClearingShape.h"

#include <vectorization.h>

#include <optional>
#include <string>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // A place in a landscape that is kept level: a building site, a road, the shore of a lake. In the landscape's own
    // space (x to the right, z to the front), but for the objects, which stand where they stand in the scene
    struct ClearingModel
    {
        ClearingShape shape{ClearingShape::Rectangle};
        // Rectangle and disc: the middle (x, z)
        Float2 position{};
        // Rectangle: the sides along x and z, and the turn in degrees about the y axis, as an object's
        Float2 size{Two<Float2>()};
        Float rotation{};
        // Disc
        Float radius{One<Float>()};
        // Outline: its corners (x, z) in either order around it, 3 or more
        std::vector<Float2> points;
        // Objects: the clearing lies around all objects of these names together (around the corners of their forms'
        // boxes), under their lowest point, and follows them. Not for objects without bounds and other landscapes, nor
        // in the form of a CSG form's operand, a light or a fog, which stand in no scene
        std::vector<std::string> objects;

        // How far the level ground reaches beyond the shape, and over how much more it blends into the ground around
        // it (0: a cliff)
        Float margin{};
        Float blend{Half<Float>()};
        // The height of the level ground; none: the mean of the ground there, for objects their lowest point
        std::optional<Float> height;

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const ClearingModel& other) const noexcept;
    };
}
