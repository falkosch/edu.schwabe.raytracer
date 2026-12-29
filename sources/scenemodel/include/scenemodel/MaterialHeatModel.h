#pragma once

#include "Substance.h"
#include "TemperatureModel.h"

#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // What a material is to a thermal camera, which its colour tells nothing about; what isn't given is its type's
    // (MaterialModel::heatProperties)
    struct MaterialHeatModel
    {
        // What it is made of, which takes up heat and lets it spread; none: its type's (MaterialModel::substance)
        std::optional<Substance> substance;

        // How thick the substance is, in millimetres: a hull around nothing, or a sheet whose other side heat gets to.
        // 0: solid, as thick as the object is. None: as things of the substance are (SubstanceProperties::thickness).
        // More than the object is thick: a wall modelled as a thin sheet that stands for a thick one
        std::optional<Float> thickness;

        // The share of a blackbody's heat that it emits, 0 to 1: paint, wood, stone, skin and water 0.9 to 0.98,
        // polished metals 0.02 to 0.1. The rest is what it reflects
        std::optional<Float> emissivity;

        // The refraction index of what heat passes through, above 0: germanium 4, zinc selenide 2.4, thin polyethylene
        // film 1. None: opaque, as glass and water are to heat
        std::optional<Float> refractionIndex;

        // What glows (an emissive material): the lumens it gives per watt, above 0, the rest warms it. None: what a
        // lamp of its colour has (lampEfficacy)
        std::optional<Float> efficacy;

        // The temperature of the parts it covers: a mesh's material, a CSG form's operand. None: the object's
        std::optional<TemperatureModel> temperature;

        [[nodiscard]] bool operator==(const MaterialHeatModel&) const = default;
    };
}
