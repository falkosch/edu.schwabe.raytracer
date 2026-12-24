#pragma once

#include "SpectrumQuantity.h"
#include "SpectrumTable.h"

#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace scenemodel
{
    // The spectrum files' directories, relative to the working directory (data/, where the app runs and finds its
    // textures, gobos and profiles): measured reflectances and transmittances (ColorSpace::Spectrum), and measured
    // emissions, a light's spectral power (ColorSpace::Emission)
    inline constexpr std::string_view SpectraDirectory = "spectra";
    inline constexpr std::string_view EmissionsDirectory = "emissions";

    // A spectrum file's text: a wavelength in nm and a value per line, separated by a comma, a semicolon or white
    // space, '#' to the end of a line a comment; the wavelengths increasing and evenly spaced (within 1e-4 of the
    // step), as measurements are. The values what the quantity allows: a fraction within 0 and 1 (a file in percent
    // would reflect more light than arrives, and a path that gains light is never cut), a power 0 or more. The
    // table, named after the file, or what is wrong with the text
    [[nodiscard]] std::expected<SpectrumTable, std::string> parseSpectrum(
        std::string_view text, std::string name, SpectrumQuantity quantity = SpectrumQuantity::Fraction
    );

    // Reads <directory>/<name>.csv: the table, or an error naming the file. The files of EmissionsDirectory are
    // powers, any other directory's fractions
    [[nodiscard]] std::expected<std::shared_ptr<const SpectrumTable>, std::string>
    loadSpectrumFile(const std::string& name, std::string_view directory = SpectraDirectory);

    // The names of the spectrum files (<directory>/*.csv, without the extension), sorted
    [[nodiscard]] std::vector<std::string> spectrumFiles(std::string_view directory = SpectraDirectory);

    // The name a spectrum's text gives itself: its first comment line before its first value, without the '#' and
    // the white space around it ("TCS09 strong red"); empty without one
    [[nodiscard]] std::string spectrumLabel(std::string_view text);

    // The label of <directory>/<name>.csv (spectrumLabel), or the name where it has none or doesn't read: what the
    // explorer shows for the file
    [[nodiscard]] std::string
    spectrumFileLabel(const std::string& name, std::string_view directory = SpectraDirectory);
}
