#pragma once

#include "../spectral/TabulatedSpectrum.h"
#include "HosekWilkieSky.h"

#include <vectorization.h>

#include <limits>
#include <memory>

namespace raytracer::sky
{
    using namespace vectorization;

    // A sun or a moon that lights the sky and the scene (SkyShader, SpaceShader), by default the Sun as the Earth sees
    // it
    struct SkyLight
    {
        // Above the horizon, below it negative, and about the vertical (radians: 0 towards -z, pi / 2 towards +x)
        Float elevation{};
        Float azimuth{};
        Float angularRadius{static_cast<Float>(HosekWilkieSky::SolarRadius)};
        // Its light on a surface facing it per the Sun's, both outside the air, by the wavelength (nm); null: the Sun's
        std::shared_ptr<const spectral::TabulatedSpectrum> perSunlight{};
        // The share of its disc that nothing hides: less than 1 while a moon or another sun stands before a sun
        Float uncovered{One<Float>()};
        // How far away it is, in one unit with the other suns and the bodies (CelestialBody::getDistance): what is
        // nearer hides it
        Float distance{std::numeric_limits<Float>::infinity()};
        // A moon or a planet: the background draws it, with its phase (Heavens), not the light its even disc
        bool isBody{};
        // Whether what the light warms late takes its course over the last day (LightInfo::ofSky, SkyCourse)
        bool hasCourse{};
    };
}
