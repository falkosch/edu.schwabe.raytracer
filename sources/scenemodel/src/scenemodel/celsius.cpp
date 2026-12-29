#include "scenemodel/celsius.h"
#include "../stdafx.h"

namespace scenemodel
{
    Float kelvinOf(const Float celsius) noexcept
    {
        return celsius - AbsoluteZero;
    }

    Float celsiusOf(const Float kelvin) noexcept
    {
        return kelvin + AbsoluteZero;
    }
}
