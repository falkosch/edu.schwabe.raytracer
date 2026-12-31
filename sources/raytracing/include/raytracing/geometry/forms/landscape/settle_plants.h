#pragma once

#include "GroundPit.h"
#include "PlantPlace.h"

#include <span>

namespace raytracer
{
    // Puts the plants whose feet stand in the pits or on their mounds onto the ground as it is there now. size: the
    // landscape's sides along x and z. What tore a pit itself stays: it lies on the ground around it
    void settlePlants(
        std::span<const GroundPit> pits, const vectorization::Float2& size, std::span<PlantPlace> places
    );
}
