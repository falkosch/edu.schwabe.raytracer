#include "scenemodel/SpectrumShape.h"
#include "../stdafx.h"

#include <algorithm>

namespace scenemodel
{
    Float8 SpectrumShape::at(const Float8& wavelengths) const noexcept
    {
        // a band of the full width w at half maximum is exp(-4 ln 2 ((x - peak) / w)^2)
        const auto gaussian = Float8(static_cast<Float>(-2.772588722239781));
        // the logistic function rises from a tenth to nine tenths over 2 ln 9
        constexpr auto logistic = static_cast<Float>(4.394449154672439);
        // within exp's range of floats
        constexpr auto limit = static_cast<Float>(80);
        auto values = Float8(bands.empty() ? One<Float>() : Zero<Float>());
        for (const auto& band : bands)
        {
            const auto width = Float8(std::max(band.width, SpectralBand::MinWidth));
            const auto offset = (wavelengths - Float8(band.peak)) / width;
            values = values + Float8(band.height) * exp(gaussian * offset * offset);
        }
        for (const auto& edge : edges)
        {
            const auto beyond = wavelengths - Float8(edge.wavelength);
            // the share of the step at each wavelength: 0 below it, 1 above it; a sharp step without the exponential
            auto share = select(beyond < Zero<Float8>(), Zero<Float8>(), One<Float8>());
            if (edge.width > Zero<Float>())
            {
                const auto exponent = clamp(Float8(-logistic / edge.width) * beyond, Float8(-limit), Float8(limit));
                share = One<Float8>() / (One<Float8>() + exp(exponent));
            }
            values = values * (Float8(edge.below) + Float8(edge.above - edge.below) * share);
        }
        return max(values, Zero<Float8>());
    }
}
