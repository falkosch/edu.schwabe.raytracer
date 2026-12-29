#include "raytracing/shading/spectral/TabulatedSpectrum.h"
#include "../../../stdafx.h"

#include "raytracing/shading/spectral/table_lookup.h"

namespace raytracer::spectral
{
    Float8 TabulatedSpectrum::at(const Float8& wavelengths) const noexcept
    {
        // (a lookup reads two values: the same everywhere with one)
        if (values.size() < 2)
        {
            return values.empty() ? Zero<Float8>() : Float8(values.front());
        }
        return lookupTable(values.data(), tableCoordinates(wavelengths, first, step, values.size()));
    }
}
