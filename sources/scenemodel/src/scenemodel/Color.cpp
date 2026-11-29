#include "scenemodel/Color.h"
#include "../stdafx.h"

namespace scenemodel
{
    Color Color::linearSRGB(const Float red, const Float green, const Float blue)
    {
        return {ColorSpace::LinearSRGB, {red, green, blue}};
    }

    Color Color::grey(const Float value)
    {
        return {ColorSpace::LinearSRGB, {value, value, value}};
    }

    Color Color::blackbody(const Float kelvin)
    {
        return {ColorSpace::Blackbody, {kelvin, Zero<Float>(), Zero<Float>()}};
    }

    Color Color::illuminant(const ColorSpace space)
    {
        return {space, {Zero<Float>(), Zero<Float>(), Zero<Float>()}};
    }
}
