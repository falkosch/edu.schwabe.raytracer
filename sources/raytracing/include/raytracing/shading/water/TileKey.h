#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Which of the tiles over a plane: its place, its size as a level of detail (twice as wide from one to the next)
    // and its layer
    struct TileKey
    {
        Int_32 x{};
        Int_32 z{};
        UInt_32 level{};
        UInt_32 layer{};

        [[nodiscard]] bool operator==(const TileKey& other) const noexcept = default;
    };
}
