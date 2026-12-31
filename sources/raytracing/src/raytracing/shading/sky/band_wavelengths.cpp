#include "raytracing/shading/sky/band_wavelengths.h"
#include "../../../stdafx.h"

#include <array>

namespace raytracer::sky
{
    Float8 bandWavelengths(const ASizeT block) noexcept
    {
        alignas(YMM_ALIGNMENT) std::array<Float, 8> wavelengths;
        for (auto lane = Zero<ASizeT>(); lane < wavelengths.size(); ++lane)
        {
            wavelengths[lane] = static_cast<Float>(320 + 40 * static_cast<int>(8 * block + lane));
        }
        return Float8(wavelengths.data());
    }
}
