#include "raytracing/shading/device/SignalPlane.h"
#include "../../../stdafx.h"

namespace raytracer
{
    SignalPlane::SignalPlane(const ASizeT widthIn, const ASizeT heightIn)
        : width(widthIn), height(heightIn), blocks((widthIn + Float8::SIZE - One<ASizeT>()) / Float8::SIZE),
          values(blocks * heightIn, Zero<Float8>())
    {
    }

    ASizeT SignalPlane::getWidth() const noexcept
    {
        return width;
    }

    ASizeT SignalPlane::getHeight() const noexcept
    {
        return height;
    }

    ASizeT SignalPlane::getBlocks() const noexcept
    {
        return blocks;
    }

    Float8* SignalPlane::row(const ASizeT index) noexcept
    {
        return values.data() + index * blocks;
    }

    const Float8* SignalPlane::row(const ASizeT index) const noexcept
    {
        return values.data() + index * blocks;
    }

    SignalPlane SignalPlane::transposed() const
    {
        SignalPlane turned(height, width);
        const auto stride = static_cast<Int8::ValueType>(blocks * Float8::SIZE);
        const auto lanes = Int8(0, 1, 2, 3, 4, 5, 6, 7);
        const auto last = Int8(static_cast<Int8::ValueType>(height) - One<Int8::ValueType>());
        const auto rows = static_cast<int>(width);
#pragma omp parallel for
        for (int row = 0; row < rows; ++row)
        {
            const auto* const column = reinterpret_cast<const Float*>(values.data()) + row;
            auto* const target = turned.row(static_cast<ASizeT>(row));
            for (auto block = Zero<ASizeT>(); block < turned.blocks; ++block)
            {
                const auto from = lanes + Int8(static_cast<Int8::ValueType>(block * Float8::SIZE));
                target[block] = gather(column, min(from, last) * Int8(stride));
            }
        }
        return turned;
    }
}
