#include "scenemodel/SpectrumTable.h"
#include "../stdafx.h"

#include <raytracing/shading/spectral/table_lookup.h>

namespace scenemodel
{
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
