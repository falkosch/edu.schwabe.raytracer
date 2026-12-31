#pragma once

#include "DugGround.h"
#include "GroundPit.h"
#include "HeightGrid.h"

#include <span>

namespace raytracer
{
    // Digs the pits into the ground: the grid's points in them sink (on their mounds they rise), and the cells that
    // they reach are divided into up to 16 times 16, so that a pit shows its shape on a coarse grid too. The cells
    // around those meet them point by point: the ground stays closed. A pit too small for that is left out, and those
    // at the landscape's edge end one cell before it
    [[nodiscard]] DugGround digPits(HeightGrid& ground, std::span<const GroundPit> pits);
}
