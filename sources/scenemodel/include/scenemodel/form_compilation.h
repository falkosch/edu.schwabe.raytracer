#pragma once

#include "FormModel.h"

#include <raytracing/geometry/forms/Form.h>

#include <memory>

namespace scenemodel
{
    // The raytracer's form, its parameters brought into the range it takes; none for a mesh, which the resources hold
    [[nodiscard]] std::unique_ptr<raytracer::Form> compileForm(const FormModel& model);
}
