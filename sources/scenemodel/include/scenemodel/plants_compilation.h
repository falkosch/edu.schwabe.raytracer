#pragma once

#include "PlantsModel.h"

#include <raytracing/geometry/forms/Form.h>
#include <raytracing/geometry/forms/landscape/PlantSpread.h>

#include <vector>

namespace scenemodel
{
    // The forms that plants of the kind have, one per variant: the trees of the seeds from its own on, or its form
    [[nodiscard]] std::vector<FormModel> plantForms(const PlantsModel& model);

    // How far the form reaches around the y axis when placed by the scale: a mesh by its vertices, other forms by the
    // corners of their bounds
    [[nodiscard]] Float crownRadius(const raytracer::Form& form, const Float3& scale) noexcept;

    // How the raytracer spreads plants of the kind, a crown of that radius on one of the size 1
    [[nodiscard]] raytracer::PlantSpread compilePlants(const PlantsModel& model, Float crownRadius) noexcept;

    // Whether plants of the two kinds stand in the same places and have the same forms: they differ in their names and
    // materials at most
    [[nodiscard]] bool samePlaces(const PlantsModel& a, const PlantsModel& b);
}
