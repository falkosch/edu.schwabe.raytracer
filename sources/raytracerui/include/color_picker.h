#pragma once

#include <scenemodel.h>

#include <string>

namespace raytracerui
{
    // Edits a colour in the space it was picked in (scenemodel::ColorSpace), as rows of the current property table
    // (propertyRow): under the label a combo of the spaces with a swatch after it (picking another space converts the
    // colour, so it looks the same), then the space's values in rows of their own. A light's colour (chromaticityOnly)
    // has no luminance of its own: the luminance values are hidden and the swatch shows the colour at full brightness.
    // Returns whether the colour changed.
    bool colorRows(const char* label, scenemodel::Color& color, bool chromaticityOnly, const std::string& help = {});

    // The colour as the swatch shows it: display-encoded sRGB, at full brightness for a light's colour
    vectorization::Float3 swatchColor(const scenemodel::Color& color, bool chromaticityOnly) noexcept;

    // A swatch of the colour on the current line, the text's height and twice as wide; not an interactive item
    void swatch(const scenemodel::Color& color, bool chromaticityOnly);

    // The lamp's name as the explorer shows it ("F2 cool white fluorescent")
    [[nodiscard]] const char* lampLabel(raytracer::spectral::Lamp lamp) noexcept;
}
