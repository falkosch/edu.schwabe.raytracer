#pragma once

#include "LandscapeModel.h"
#include "ObjectsFootprint.h"

#include <raytracing/geometry/forms/landscape/LandscapeParameters.h>
#include <vectorization.h>

#include <functional>
#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // The footprint of the scene's objects of that name
    using FootprintLookup = std::function<ObjectsFootprint(const std::string& name)>;

    // What the raytracer generates the landscape from: a clearing per clearing of the model, in its order. A disc
    // becomes the outline of a polygon around it, objects the hull of their corners seen from above, at the height of
    // the lowest (the mean of the ground there where they stand on it); a clearing without an outline (none of its
    // objects is there, or without objects at all: footprints is null) has no corners and levels nothing
    [[nodiscard]] raytracer::LandscapeParameters
    compileLandscape(const LandscapeModel& model, const FootprintLookup& footprints = nullptr);
}
