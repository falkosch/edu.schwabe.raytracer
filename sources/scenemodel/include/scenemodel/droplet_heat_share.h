#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // How much of what a fog of water droplets takes of the visible light it takes of the heat of 10 micrometres, by
    // their diameter (micrometres, above 0): hardly any in haze and smoke (1), half in thin fog (10), all in
    // dense fog and rain (from 20 on). Van de Hulst's anomalous diffraction, large droplets twice their shadow
    [[nodiscard]] Float dropletHeatShare(Float diameter) noexcept;
}
