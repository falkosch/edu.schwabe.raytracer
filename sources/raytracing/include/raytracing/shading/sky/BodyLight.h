#pragma once

#include "../spectral/TabulatedSpectrum.h"
#include "BodyShadow.h"

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // A light that falls on a moon or a planet: a sun's, or what the planet it circles reflects (earthshine)
    struct BodyLight
    {
        // The unit direction towards it from the body, in the world
        Float4 direction;
        // On a surface facing it per the Sun's on the Earth outside the air (SkyLight::perSunlight); null: as much
        std::shared_ptr<const spectral::TabulatedSpectrum> perSunlight;
        // Its angular radius from there (radians), and what may stand before it
        Float angularRadius{};
        std::vector<BodyShadow> shadows{};
        // Its power on a surface facing it at all wavelengths (W / m^2), which warms the body: the Sun's on the Earth
        Float watts{static_cast<Float>(1361)};
    };
}
