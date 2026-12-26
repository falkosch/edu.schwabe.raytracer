#pragma once

#include "FormModel.h"

#include <raytracing/geometry/forms/Form.h>
#include <raytracing/shading/fog/FormDepth.h>

#include <memory>

namespace scenemodel
{
    // A fog's form as the scene has it, and its depths once a soft edge needed them
    struct CompiledFogForm
    {
        FormModel model;
        std::shared_ptr<const raytracer::Form> form;
        std::shared_ptr<const raytracer::FormDepth> depth;
    };
}
