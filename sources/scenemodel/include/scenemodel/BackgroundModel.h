#pragma once

#include "BackgroundKind.h"
#include "Color.h"

#include <raytracing/shading/shaders/EnvironmentProjection.h>

#include <string>

namespace scenemodel
{
    using namespace vectorization;

    struct BackgroundModel
    {
        BackgroundKind kind{BackgroundKind::Color};

        // Color: the radiance it shows, as picked (not normalized)
        Color color{Color::grey(0.f)};

        // Environment: the image in data/textures (without .ppm), its projection and, for AllSkyFisheye, the radius of
        // its horizon in the image (half its width covers 0.5)
        std::string texture;
        raytracer::EnvironmentProjection projection{raytracer::EnvironmentProjection::FisheyeDome};
        Float horizonRadius{0.5f};

        bool operator==(const BackgroundModel&) const = default;
    };
}
