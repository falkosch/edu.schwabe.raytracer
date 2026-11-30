#include "scenemodel/Color.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        bool sameMembers(const Color& a, const Color& b)
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [space, values] = a;
            const auto& [otherSpace, otherValues] = b;
            return space == otherSpace && allTrue3(values == otherValues);
        }
    }

    bool Color::operator==(const Color& other) const
    {
        return sameMembers(*this, other);
    }

    Color Color::linearSRGB(const Float red, const Float green, const Float blue)
    {
        return {ColorSpace::LinearSRGB, Float3(red, green, blue)};
    }

    Color Color::grey(const Float value)
    {
        return {ColorSpace::LinearSRGB, Float3(value)};
    }

    Color Color::blackbody(const Float kelvin)
    {
        return {ColorSpace::Blackbody, Float3(kelvin, Zero<Float>(), Zero<Float>())};
    }

    Color Color::illuminant(const ColorSpace space)
    {
        return {space, Zero<Float3>()};
    }
}
