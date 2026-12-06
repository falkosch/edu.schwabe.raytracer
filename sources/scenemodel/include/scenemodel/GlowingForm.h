#pragma once

#include <raytracing/geometry/forms/Form.h>
#include <vectorization.h>

#include <memory>

namespace scenemodel
{
    using namespace vectorization;

    // The form of a form light that can't be a light's shape but glows, and the area of its surface as the light
    // places it: its glowing object shows the light's radiance, without shadow rays to it
    struct GlowingForm
    {
        std::shared_ptr<const raytracer::Form> form;
        Float area{Zero<Float>()};
    };
}
