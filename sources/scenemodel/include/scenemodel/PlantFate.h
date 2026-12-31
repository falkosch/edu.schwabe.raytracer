#pragma once

#include <raytracing/geometry/forms/landscape/GroundPit.h>
#include <raytracing/geometry/forms/tree/TreeDamage.h>
#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    // What became of a plant on a landscape (damagePlants): the parts that it lost, the share of its dead wood that
    // moss covers, and the pit that its roots left in the ground if a storm tore it out
    struct PlantFate
    {
        raytracer::TreeDamage damage;
        vectorization::Float moss{};
        std::optional<raytracer::GroundPit> pit;
    };
}
