#pragma once

#include "Color.h"

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // Light from everywhere, the stand-in for the light other surfaces reflect where no diffuse rays gather it (in
    // Whitted ray tracing, and the further bounces at the hits of diffuse rays): it lights a white surface to its
    // brightness (before exposure), in its colour's chromaticity. Or it follows the background: its radiance averaged
    // over all directions (a sky's with its sun) times a share, in place of the colour and the brightness
    struct AmbientLightModel
    {
        Color color{};
        Float brightness{};
        // the factor of the background's mean radiance (1: as if nothing hid it); none for the colour and the
        // brightness
        std::optional<Float> backgroundShare{};

        [[nodiscard]] bool operator==(const AmbientLightModel&) const = default;
    };
}
