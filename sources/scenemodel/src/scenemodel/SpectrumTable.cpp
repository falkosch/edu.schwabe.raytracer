#include "scenemodel/SpectrumTable.h"
#include "../stdafx.h"

#include <raytracing/shading/spectral/table_lookup.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <algorithm>
#include <array>

namespace scenemodel
{
    SpectrumTable SpectrumTable::ofShape(SpectrumShape shape)
    {
        constexpr ASizeT Count = 401;
        constexpr ASizeT Blocks = (Count + 7) / 8;
        const auto steps = Float8(
            Zero<Float>(), One<Float>(), static_cast<Float>(2), static_cast<Float>(3), static_cast<Float>(4),
            static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
        );
        std::vector<Float> values(Blocks * 8);
        alignas(YMM_ALIGNMENT) std::array<Float, 8> block{};
        for (auto index = Zero<ASizeT>(); index < Blocks; ++index)
        {
            const auto wavelengths = Float8(raytracer::spectral::LAMBDA_MIN + static_cast<Float>(8 * index)) + steps;
            store(shape.at(wavelengths), block.data());
            std::ranges::copy(block, values.begin() + static_cast<std::ptrdiff_t>(8 * index));
        }
        values.resize(Count);
        return {{}, raytracer::spectral::LAMBDA_MIN, One<Float>(), std::move(values), std::move(shape)};
    }

    Float8 SpectrumTable::at(const Float8& wavelengths) const noexcept
    {
        if (values.empty())
        {
            return Zero<Float8>();
        }
        if (values.size() == 1 || !(step > Zero<Float>()))
        {
            return Float8(values.front());
        }
        return raytracer::spectral::lookupTable(
            values.data(), raytracer::spectral::tableCoordinates(wavelengths, first, step, values.size())
        );
    }
}
