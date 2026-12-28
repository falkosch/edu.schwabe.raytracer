#pragma once

#include "SpectrumShape.h"

#include <vectorization.h>

#include <optional>
#include <string>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // A colour's spectrum as a table (ColorSpace::Spectrum): a reflectance or transmittance measured every step nm from
    // first on, linear between the values and held beyond them. From a file of data/spectra (file: its name without
    // the extension, spectrum_file.h), written into the scene (file empty) or a parametric spectrum's values (shape).
    // Its colour is the one under D65 (toXYZ). A measured emission's alike (ColorSpace::Emission, data/emissions)
    struct SpectrumTable
    {
        std::string file;
        Float first{};
        // above 0 where there are two values or more
        Float step{};
        std::vector<Float> values;
        // the parametric spectrum the values are of, which the scene file keeps in their place
        std::optional<SpectrumShape> shape{};

        [[nodiscard]] bool operator==(const SpectrumTable&) const = default;

        // The shape's values every nm over the visible range, from LAMBDA_MIN to LAMBDA_MAX, the shape kept
        [[nodiscard]] static SpectrumTable ofShape(SpectrumShape shape);

        // The values at the wavelengths (nm): linear between the table's, held beyond them; 0 without values
        [[nodiscard]] Float8 at(const Float8& wavelengths) const noexcept;
    };
}
