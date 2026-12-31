#pragma once

#include <vectorization.h>

#include <bit>

namespace raytracer
{
    using namespace vectorization;

    // The values of a cube of Resolution (a power of two) texels a side, x fastest, that repeats, at 8 points in
    // texels: linear between the 8 texels around each
    template <ASizeT Resolution>
    [[nodiscard]] Float8 lookUpNoiseCube(const Float* const values, const Float3x8& along) noexcept
    {
        const auto cellsX = floor(along.soaX);
        const auto cellsY = floor(along.soaY);
        const auto cellsZ = floor(along.soaZ);
        const auto withinX = along.soaX - cellsX;
        const auto withinY = along.soaY - cellsY;
        const auto withinZ = along.soaZ - cellsZ;

        // the 8 texels around each point: the table repeats
        const auto mask = Int8(static_cast<Int>(Resolution - One<ASizeT>()));
        const auto one = One<Int8>();
        const auto indexX = convert<Int8>(cellsX);
        const auto indexY = convert<Int8>(cellsY);
        const auto indexZ = convert<Int8>(cellsZ);
        constexpr auto RowBits = static_cast<Int>(std::countr_zero(Resolution));
        const auto lowX = indexX & mask;
        const auto highX = (indexX + one) & mask;
        const auto lowY = (indexY & mask) << RowBits;
        const auto highY = ((indexY + one) & mask) << RowBits;
        const auto lowZ = (indexZ & mask) << (2 * RowBits);
        const auto highZ = ((indexZ + one) & mask) << (2 * RowBits);
        const auto alongRow = [&](const Int8& row)
        {
            const auto low = gather(values, row | lowX);
            return multiplyAdd(gather(values, row | highX) - low, withinX, low);
        };
        const auto across = [&](const Int8& plane)
        {
            const auto low = alongRow(plane | lowY);
            return multiplyAdd(alongRow(plane | highY) - low, withinY, low);
        };
        const auto low = across(lowZ);
        return multiplyAdd(across(highZ) - low, withinZ, low);
    }

    // Points askew, by a rotation of thirds and two thirds, times the scale: no level cut through a cube that repeats
    // shows its repetition in rows
    [[nodiscard]] inline Float3x8 askew(const Float3x8& points, const Float scale) noexcept
    {
        const auto third = Float8(scale / static_cast<Float>(3));
        const auto twoThirds = third + third;
        return Float3x8(
            twoThirds * (points.soaX + points.soaZ) - third * points.soaY,
            twoThirds * (points.soaX + points.soaY) - third * points.soaZ,
            twoThirds * (points.soaY + points.soaZ) - third * points.soaX
        );
    }
}
