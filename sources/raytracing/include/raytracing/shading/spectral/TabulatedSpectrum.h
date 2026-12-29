#pragma once

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer::spectral
{
    using namespace vectorization;

    // A spectrum tabulated at evenly spaced wavelengths (first, first + step, ...), linear between them and held at
    // the ends beyond them: a light's spectrum that no formula gives (the sun's through the atmosphere)
    struct TabulatedSpectrum
    {
        Float first;
        Float step;
        std::vector<Float> values;

        // What sensors see of it, which look beyond the visible: a table of its own, where the values above end before
        // the light does (null: these values)
        std::shared_ptr<const TabulatedSpectrum> toSensors{};

        // The spectrum at the wavelengths (nm)
        [[nodiscard]] Float8 at(const Float8& wavelengths) const noexcept;
    };
}
