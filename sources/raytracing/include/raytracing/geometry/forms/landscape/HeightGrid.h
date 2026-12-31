#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Heights at the points of a grid around the y axis, a row along x per step along z. The points lie off the grid's
    // lines at random, those of the edges along their edge alone and the corners not: rivers that run from point to
    // point would follow the lines otherwise. Each row takes a multiple of 8 places (stride), so that it is read and
    // written 8 points at a time; what lies past its columns is of no meaning
    class HeightGrid
    {
    public:
        using Values = std::vector<Float, AlignedAllocator<Float, YMM_ALIGNMENT>>;

        HeightGrid() noexcept = default;

        // How far a point lies off its place along each axis at most, in steps of the grid
        static constexpr auto MaxShift = static_cast<Float>(0.35);

        // cells: how many along the longer side (at least 1; along the other as many as fit, about square), the sides
        // above 0
        HeightGrid(const Float2& size, UInt_32 cells);

        [[nodiscard]] ASizeT getColumns() const noexcept;
        [[nodiscard]] ASizeT getRows() const noexcept;
        [[nodiscard]] ASizeT getStride() const noexcept;

        // The grid's steps along x and z
        [[nodiscard]] Float2 getSpacing() const noexcept;

        // The heights and the points' places along x and z, row after row of getStride() places
        [[nodiscard]] Values& getHeights() noexcept;
        [[nodiscard]] const Values& getHeights() const noexcept;
        [[nodiscard]] const Values& getXs() const noexcept;
        [[nodiscard]] const Values& getZs() const noexcept;

        // The same ground by every steps-th of its columns and rows (at least 1) and the last ones
        [[nodiscard]] HeightGrid coarser(ASizeT steps) const;

        // The lowest and the highest of its heights
        [[nodiscard]] Float lowest() const noexcept;
        [[nodiscard]] Float highest() const noexcept;

    private:
        // The stride of so many columns
        [[nodiscard]] static ASizeT strideOf(ASizeT columns) noexcept;

        ASizeT columns{};
        ASizeT rows{};
        ASizeT stride{};
        Float2 spacing{};
        Values heights;
        Values xs;
        Values zs;
    };
}
