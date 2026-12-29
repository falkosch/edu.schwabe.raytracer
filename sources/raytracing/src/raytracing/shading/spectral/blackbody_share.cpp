#include "raytracing/shading/spectral/blackbody_share.h"
#include "../../../stdafx.h"

namespace raytracer::spectral
{
    Float blackbodyShare(const Float kelvin, const WavelengthRange& range) noexcept
    {
        if (!(kelvin > Zero<Float>()))
        {
            return Zero<Float>();
        }
        // h c / k (nm K)
        constexpr auto SecondRadiation = static_cast<Float>(1.438776877e7);
        // Planck's law over x = h c / (lambda k T): the share is 15 / pi^4 times the integral of x^3 / (e^x - 1), by
        // the middles of its steps
        constexpr ASizeT Blocks = 16;
        constexpr ASizeT Lanes = 8;
        const auto nearest = SecondRadiation / (kelvin * (range.first + range.width));
        const auto step = (SecondRadiation / (kelvin * range.first) - nearest) / static_cast<Float>(Blocks * Lanes);
        const auto lanes = Float8(0, 1, 2, 3, 4, 5, 6, 7) + Half<Float8>();
        auto sum = Zero<Float8>();
        for (auto block = Zero<ASizeT>(); block < Blocks; ++block)
        {
            const auto x = Float8(nearest) + (Float8(static_cast<Float>(block * Lanes)) + lanes) * Float8(step);
            // (as e^-x: without an overflow for the cold)
            const auto decay = exp(-x);
            sum += x * x * x * decay / (One<Float8>() - decay);
        }
        const auto piSquared = Pi<Float>() * Pi<Float>();
        return horizontalSum(sum) * step * static_cast<Float>(15) / (piSquared * piSquared);
    }
}
