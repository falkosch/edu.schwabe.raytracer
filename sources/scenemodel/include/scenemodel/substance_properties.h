#pragma once

#include "Substance.h"
#include "SubstanceProperties.h"

namespace scenemodel
{
    // The substance's typical values: the conductivity and the capacity as ISO 10456 has them for building materials
    // and handbooks for the rest, the emissivity as the tables for thermal cameras have it, but water's, which follows
    // from its index (Segelstein 1981: along the normal, where tables have the mean of rough water, 0.96 to 0.98)
    [[nodiscard]] SubstanceProperties substanceProperties(Substance substance) noexcept;
}
