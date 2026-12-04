#pragma once

#include "Color.h"

namespace scenemodel
{
    using namespace vectorization;

    // Light from everywhere, the stand-in for the light other surfaces reflect where no diffuse rays gather it (in
    // Whitted ray tracing, and the further bounces at the hits of diffuse rays): it lights a white surface to its
    // brightness (before exposure), in its colour's chromaticity
    struct AmbientLightModel
    {
        Color color{};
        Float brightness{};

        [[nodiscard]] bool operator==(const AmbientLightModel&) const = default;
    };
}
