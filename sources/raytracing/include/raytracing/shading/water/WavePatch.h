#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A square of water with its waves (WavePatches), at the nodes of a grid over the still water: where the waves have
    // moved each and how the surface lies there (WaterMotion), row after row along x, in whole vectors
    struct WavePatch
    {
        // Nodes along an edge: the first corner of each cell
        static constexpr ASizeT Cells = 64;
        static constexpr ASizeT Size = Cells * Cells;

        alignas(YMM_ALIGNMENT) Float shiftX[Size];
        alignas(YMM_ALIGNMENT) Float height[Size];
        alignas(YMM_ALIGNMENT) Float shiftZ[Size];
        alignas(YMM_ALIGNMENT) Float slopeX[Size];
        alignas(YMM_ALIGNMENT) Float slopeZ[Size];
        alignas(YMM_ALIGNMENT) Float area[Size];
    };
}
