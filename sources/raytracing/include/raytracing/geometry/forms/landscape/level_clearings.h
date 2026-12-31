#pragma once

#include "HeightGrid.h"
#include "LevelClearing.h"

#include <optional>
#include <span>
#include <vector>

namespace raytracer
{
    // Brings the ground within each clearing to its height and blends it into the ground around. The points of every
    // cell that a clearing touches lie at its height, so that no part of the ground stands above it between them. Where
    // clearings overlap, the lowest counts; between them the ground follows each by how near it is. Returns each
    // clearing's height, none where it has no outline or, for one that takes the mean of its ground, lies beside it
    std::vector<std::optional<Float>> levelClearings(HeightGrid& grid, std::span<const LevelClearing> clearings);
}
