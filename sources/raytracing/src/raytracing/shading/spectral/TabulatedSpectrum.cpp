#include "raytracing/shading/spectral/TabulatedSpectrum.h"
#include "../../../stdafx.h"

#include "raytracing/shading/spectral/table_lookup.h"

namespace raytracer::spectral
{
    Float8 TabulatedSpectrum::at(const Float8& wavelengths) const noexcept
    {
        if (values.empty())
        {
            return Zero<Float8>();
        }
        return lookupTable(values.data(), tableCoordinates(wavelengths, first, step, values.size()));
    }
}
