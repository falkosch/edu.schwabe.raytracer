#pragma once

#include "../meshes/Mesh.h"
#include "FallPlace.h"
#include "LevelClearing.h"
#include "PlantGrid.h"

#include <vectorization.h>

#include <optional>
#include <span>

namespace raytracer
{
    // Where a tree of the length that stands at the foot (on the ground of a landscape of the sides along x and z) can
    // fall: the way that is nearest to the direction (in degrees from +x towards +z), no farther from it than the
    // spread, on which it lies on the ground and reaches neither into a clearing (by its crown's radius) nor over the
    // landscape's edge (but where overEdge says so: nothing carries it there) nor through what stands there (its feet,
    // each that far away). None: there is no such way
    [[nodiscard]] std::optional<FallPlace> findFall(
        const Mesh& ground, const vectorization::Float2& size, std::span<const LevelClearing> clearings,
        const PlantGrid& standing, const vectorization::Float4& foot, vectorization::Float length,
        vectorization::Float crownRadius, vectorization::Float distance, vectorization::Float direction,
        vectorization::Float spread, bool overEdge = false
    );
}
