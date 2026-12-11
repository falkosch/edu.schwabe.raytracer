#include "scenemodel/Color.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const Color& a, const Color& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [space, values, lamp, spectrum] = a;
            const auto& [otherSpace, otherValues, otherLamp, otherSpectrum] = b;
            const auto sameSpectrum =
                spectrum == otherSpectrum || (spectrum && otherSpectrum && *spectrum == *otherSpectrum);
            return space == otherSpace && allTrue(values == otherValues) && lamp == otherLamp && sameSpectrum;
        }
    }

    bool Color::operator==(const Color& other) const noexcept
    {
        return sameMembers(*this, other);
    }

    Color Color::linearSRGB(const Float red, const Float green, const Float blue) noexcept
    {
        return {ColorSpace::LinearSRGB, Float3(red, green, blue)};
    }

    Color Color::grey(const Float value) noexcept
    {
        return {ColorSpace::LinearSRGB, Float3(value)};
    }

    Color Color::blackbody(const Float kelvin) noexcept
    {
        return {ColorSpace::Blackbody, Float3(kelvin, Zero<Float>(), Zero<Float>())};
    }

    Color Color::illuminant(const ColorSpace space) noexcept
    {
        return {space, Zero<Float3>()};
    }

    Color Color::ofLamp(const raytracer::spectral::Lamp lamp) noexcept
    {
        return {ColorSpace::Lamp, Zero<Float3>(), lamp};
    }

    Color Color::narrowBand(const Float peak, const Float width) noexcept
    {
        return {ColorSpace::NarrowBand, Float3(peak, width, Zero<Float>())};
    }

    Color Color::ofSpectrum(std::shared_ptr<const SpectrumTable> table) noexcept
    {
        return {ColorSpace::Spectrum, Zero<Float3>(), {}, std::move(table)};
    }

    Color Color::ofEmission(std::shared_ptr<const SpectrumTable> table) noexcept
    {
        return {ColorSpace::Emission, Zero<Float3>(), {}, std::move(table)};
    }
}
