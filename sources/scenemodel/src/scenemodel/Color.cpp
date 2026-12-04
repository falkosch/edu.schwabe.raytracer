#include "scenemodel/Color.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const Color& a, const Color& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [space, values] = a;
            const auto& [otherSpace, otherValues] = b;
            return space == otherSpace && allTrue(values == otherValues);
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
}
