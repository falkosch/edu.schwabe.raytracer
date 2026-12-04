#pragma once

#include <vectorization.h>

#include <array>

namespace raytracer
{
    using namespace vectorization;

    // A table of constants as Floats, from literals that don't fix its precision: floatArray({0.2126, 0.7152, 0.0722})
    template <ASizeT Size>
    [[nodiscard]] constexpr std::array<Float, Size> floatArray(const Float_64 (&values)[Size]) noexcept
    {
        std::array<Float, Size> result{};
        for (ASizeT i = 0; i < Size; ++i)
        {
            result[i] = static_cast<Float>(values[i]);
        }
        return result;
    }
}
