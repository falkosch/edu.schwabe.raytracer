#pragma once

#include "PlantFate.h"
#include "PlantsModel.h"
#include "StormModel.h"

#include <raytracing/geometry/forms/landscape/LandscapeParameters.h>
#include <raytracing/geometry/forms/landscape/PlantGrid.h>
#include <raytracing/geometry/forms/landscape/PlantPlace.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>

#include <span>
#include <vector>

namespace scenemodel
{
    // The trunks of the plants on a landscape of the sides along x and z, and those at the other feet (x, z), which
    // what falls doesn't fall through
    [[nodiscard]] raytracer::PlantGrid standingTrunks(
        std::span<const PlantsModel> kinds, const Float2& size, std::span<const raytracer::PlantPlace> places,
        std::span<const Float2> others
    );

    // What became of each of the plants that a landscape's kinds put on its ground: which trees have died, and how long
    // ago, and what a storm did to them. Those that it felled are turned to where they lie, and their trunks added to
    // what stands (standingTrunks). crownRadii: per kind, one of the size 1. The damages come in steps, so that many
    // trees share one's mesh, and each with a seed of its own. A storm meets those first that stand upwind, and more of
    // it those at the wood's edges and behind gaps, the ones it tears itself too (WoodShelter)
    [[nodiscard]] std::vector<PlantFate> damagePlants(
        std::span<const PlantsModel> kinds, const StormModel& storm, const raytracer::Mesh& ground,
        const raytracer::LandscapeParameters& landscape, std::span<const Float> crownRadii,
        raytracer::PlantGrid& standing, std::span<raytracer::PlantPlace> places
    );
}
