#pragma once

#include <vectorization.h>

#include <string>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // A colour's spectrum as a table (ColorSpace::Spectrum): a reflectance or transmittance measured every step nm from
    // first on, linear between the values and held beyond them. From a file of data/spectra (file: its name without
    // the extension, spectrum_file.h) or written into the scene (file empty). Its colour is the one under D65 (toXYZ).
    // A measured emission's alike (ColorSpace::Emission, data/emissions)
    struct SpectrumTable
    {
        std::string file;
        Float first{};
        // above 0 where there are two values or more
        Float step{};
        std::vector<Float> values;

        [[nodiscard]] bool operator==(const SpectrumTable&) const = default;

        // The values at the wavelengths (nm): linear between the table's, held beyond them; 0 without values
        [[nodiscard]] Float8 at(const Float8& wavelengths) const noexcept;
    };
}
