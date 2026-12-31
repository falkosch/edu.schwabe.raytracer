#pragma once

#include "../csg/CSGLayer.h"
#include "../meshes/Mesh.h"
#include "LevelClearing.h"
#include "PlantPlace.h"
#include "PlantSpread.h"

#include <vectorization.h>

#include <span>
#include <vector>

namespace raytracer
{
    // The most plants on a landscape
    inline constexpr vectorization::ASizeT MaxPlants = vectorization::ASizeT{1} << 20;

    // Where plants of those kinds stand on a landscape of the sides along x and z: on its ground, their crowns beside
    // its clearings and where the cuts open the ground (a tunnel under them doesn't; null for none), the kinds one
    // after the other, no more than most. A plant's place comes from the seed of its kind and the square of the
    // landscape that it lies in, so that a larger landscape, other limits or kinds after it leave it where it is, and a
    // somewhat higher density adds plants between those that are there; kinds of one seed have places of their own. The
    // same with every compiler and any number of threads
    [[nodiscard]] std::vector<PlantPlace> placePlants(
        const Mesh& ground, const vectorization::Float2& size, std::span<const LevelClearing> clearings,
        std::span<const PlantSpread> kinds, const CSGLayer* cuts = nullptr, vectorization::ASizeT most = MaxPlants
    );
}
