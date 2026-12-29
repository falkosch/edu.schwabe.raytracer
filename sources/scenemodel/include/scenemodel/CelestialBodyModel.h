#pragma once

#include "Color.h"
#include "OrbitCenter.h"
#include "OrbitModel.h"
#include "RingsModel.h"

#include <raytracing/shading/sky/SurfaceKind.h>

#include <vectorization.h>

#include <optional>
#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // A moon or a planet in the sky, by default much like the Moon: its orbit and its size put it where it is, as
    // large and with the phase that it has (celestialPlaces); its surface comes from a seed
    // (raytracer::sky::CelestialBody)
    struct CelestialBodyModel
    {
        std::string name;
        OrbitCenter around{OrbitCenter::Planet};
        OrbitModel orbit;
        // km, above 0
        Float radius{static_cast<Float>(1737.4)};
        raytracer::sky::SurfaceKind surface{raytracer::sky::SurfaceKind::Rock};
        // Rock: how bright its full disc is per a white screen's in its place (the geometric albedo); gas: what its
        // clouds reflect
        Color color{Color::linearSRGB(static_cast<Float>(0.17), static_cast<Float>(0.155), static_cast<Float>(0.14))};
        // Another surface (0 to StarsModel::MaxSeed)
        int seed{1};
        // The factor of its light: 1 as faint as it is beside the day's sky
        Float brightness{One<Float>()};
        // Rock (0 to 1): how much of it dark plains cover, how rough its craters are
        Float plains{static_cast<Float>(0.35)};
        Float craters{One<Float>()};
        // Gas (0 to 1): how much its bands differ, how much they whirl into each other
        Float bands{Half<Float>()};
        Float turbulence{Half<Float>()};
        // Its axis against its orbit's (degrees, 0 to 180), and its turn against the stars (days; 0: it always shows
        // the same side to what it circles, as most moons do)
        Float axialTilt{};
        Float rotationPeriod{};
        std::optional<RingsModel> rings;

        [[nodiscard]] bool operator==(const CelestialBodyModel& other) const noexcept = default;
    };
}
