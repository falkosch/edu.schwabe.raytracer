#include "raytracing/common/PassIndexMap.h"
#include "../../stdafx.h"

namespace raytracer
{
    PassIndexMap::PassIndexMap() noexcept : resolution(Zero<Size2>())
    {
    }

    PassIndexMap::PassIndexMap(const Size2& resolutionIn)
        : resolution(resolutionIn), indices(x(resolutionIn) * y(resolutionIn), Zero<UInt_32>())
    {
    }

    const Size2& PassIndexMap::getResolution() const noexcept
    {
        return resolution;
    }

    UInt_32& PassIndexMap::operator[](const ASizeT index) noexcept
    {
        return indices[index];
    }

    UInt_32 PassIndexMap::operator[](const ASizeT index) const noexcept
    {
        return indices[index];
    }

    UInt_32 PassIndexMap::at(const ASizeT column, const ASizeT row) const noexcept
    {
        if (column >= x(resolution) || row >= y(resolution))
        {
            return Zero<UInt_32>();
        }
        return indices[row * x(resolution) + column];
    }
}
