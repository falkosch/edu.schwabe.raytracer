#pragma once

#include <raytracing/geometry/forms/Form.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>

#include <memory>
#include <vector>

namespace scenemodel
{
    // A form with the generated meshes that its operands borrow
    struct HeldForm
    {
        std::vector<std::shared_ptr<const raytracer::Mesh>> meshes;
        std::unique_ptr<const raytracer::Form> form;
    };
}
