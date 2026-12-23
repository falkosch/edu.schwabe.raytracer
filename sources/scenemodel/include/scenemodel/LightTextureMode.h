#pragma once

namespace scenemodel
{
    // What the image on a light's glowing surface does to its light
    enum class LightTextureMode
    {
        // The image spreads the light's power over the surface: its mean counts as 1 (a screen, whose brightness is
        // the light's whatever it shows)
        Distribute,

        // The image is a transmission, at most 1 per channel: it takes light away (a slide, a stained panel)
        Filter
    };
}
