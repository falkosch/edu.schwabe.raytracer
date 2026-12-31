#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The feet of the plants placed so far, by the cells of a grid over the landscape: which are near a point, 8 at a
    // time
    class PlantGrid
    {
    public:
        // Around the y axis, of about as many plants
        PlantGrid(const Float2& size, ASizeT plants);

        void add(Float x, Float z);

        // Points along a trunk of the length that lies from the foot on, in the direction in degrees from +x towards
        // +z, that far apart; not its first two, which are the foot's own
        void addLine(const Float4& foot, Float direction, Float length, Float distance);

        // Whether one of them is nearer to the point than the distance
        [[nodiscard]] bool anyNearer(Float x, Float z, Float distance) const noexcept;

    private:
        // Up to 8 feet of a cell, the lanes without one infinitely far away, and the block before it
        struct Block
        {
            Float8 xs;
            Float8 zs;
            ASizeT count{};
            UInt_32 next{};
        };

        static constexpr UInt_32 None = ~UInt_32{};

        // The cells along x and z, and how many go into a unit
        ASizeT columns;
        ASizeT rows;
        Float2 halfSize;
        Float cellsPerUnit;
        // each cell's last block
        std::vector<UInt_32> blockOf;
        std::vector<Block, AlignedAllocator<Block, YMM_ALIGNMENT>> blocks;

        [[nodiscard]] static ASizeT cellOf(Float offset, Float cellsPerUnit, ASizeT cells) noexcept;
    };
}
