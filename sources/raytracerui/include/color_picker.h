#pragma once

#include <scenemodel.h>

namespace raytracerui
{
    // Edits a colour in the space it was picked in (scenemodel::ColorSpace): a swatch, a combo of the spaces (picking
    // another one converts the colour, so it looks the same) and the space's values. A light's colour (chromaticityOnly)
    // has no luminance of its own: the luminance values are hidden and the swatch shows the colour at full brightness.
    // Returns whether the colour changed.
    bool colorPicker(const char* label, scenemodel::Color& color, bool chromaticityOnly);

    // The colour as the swatch shows it: display-encoded sRGB, at full brightness for a light's colour
    scenemodel::Vector3 swatchColor(const scenemodel::Color& color, bool chromaticityOnly);
}
