#pragma once

#include "raytracing/shading/LightShade.h"
#include "raytracing/shading/sky/clouds/Clouds.h"

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // What the clouds took of the suns' light over the last day (SkyCourse). Their shadows of a while ago lay where the
    // wind has carried them on from; earlier ones are other clouds', which take what they do on average
    struct CloudCourse
    {
        std::shared_ptr<const sky::Clouds> clouds;
        // The suns' shades now, in their order; null for one below the horizon
        std::vector<std::shared_ptr<const LightShade>> shades;
        // How far the wind carries them per second, in the scene's units
        Float4 wind{Zero<Float4>()};
        // Over how many seconds as many clouds pass a place as make an average of them
        Float lasting{static_cast<Float>(1500)};
    };
}
