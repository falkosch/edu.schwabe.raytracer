#pragma once

#include "FormOperandModel.h"
#include "LandscapeModel.h"
#include "ObjectsFootprint.h"

#include <raytracing/geometry/forms/landscape/LandscapeParameters.h>
#include <vectorization.h>

#include <functional>
#include <string>
#include <vector>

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

    // How many of its grid cells along each axis the mesh of a landscape takes as one while it is edited by a drag
    // (raytracer::LandscapeParameters::coarseness): so many that at most 128 are left along its longer side
    [[nodiscard]] UInt_32 quickCoarseness(const LandscapeModel& model) noexcept;

    // The solids that are cut out of the landscape, a cut each in their order: those around objects become boxes,
    // turned about the y axis as the least area around the objects' corners seen from above has it. A cut without a
    // solid (none of its objects is there, or without objects at all: footprints is null) is left out, its material
    // too
    [[nodiscard]] std::vector<FormOperandModel>
    landscapeCuts(const LandscapeModel& model, const FootprintLookup& footprints = nullptr);
}
