#pragma once

#include "SpectrumTable.h"

#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace scenemodel
{
    // The spectrum files' directory, relative to the working directory (data/, where the app runs and finds its
    // textures, gobos and profiles)
    inline constexpr std::string_view SpectraDirectory = "spectra";

    // A spectrum file's text: a wavelength in nm and a value per line, separated by a comma, a semicolon or white
    // space, '#' to the end of a line a comment; the wavelengths increasing and evenly spaced (within 1e-4 of the
    // step), as measurements are. The table, named after the file, or what is wrong with the text
    [[nodiscard]] std::expected<SpectrumTable, std::string> parseSpectrum(std::string_view text, std::string name);

    // Reads spectra/<name>.csv: the table, or an error naming the file
    [[nodiscard]] std::expected<std::shared_ptr<const SpectrumTable>, std::string>
    loadSpectrumFile(const std::string& name);

    // The names of the spectrum files (spectra/*.csv, without the extension), sorted
    [[nodiscard]] std::vector<std::string> spectrumFiles();

    // The name a spectrum's text gives itself: its first comment line before its first value, without the '#' and
    // the white space around it ("TCS09 strong red"); empty without one
    [[nodiscard]] std::string spectrumLabel(std::string_view text);

    // The label of spectra/<name>.csv (spectrumLabel), or the name where it has none or doesn't read: what the
    // explorer shows for the file
    [[nodiscard]] std::string spectrumFileLabel(const std::string& name);
}
