#pragma once

#include "BodyRings.h"
#include "SurfaceKind.h"

#include <vectorization.h>

#include <optional>

namespace raytracer::sky
{
    using namespace vectorization;

    // How a moon or a planet looks (CelestialBody)
    struct BodyLook
    {
        SurfaceKind surface{SurfaceKind::Rock};
        // Linear sRGB, within [0, 1]. Rock: how bright its full disc is per a white screen's in its place (the
        // geometric albedo: the Moon's bright highlands about 0.16). Gas: what its clouds reflect
        Float4 color{zeroW(Float4(static_cast<Float>(0.16)))};
        // Another surface
        UInt_32 seed{1};
        // Rock: how much of it dark plains cover, and how rough its craters make it (0 to 1)
        Float plains{static_cast<Float>(0.35)};
        Float craters{One<Float>()};
        // Gas: how much its bands differ, and how much they whirl into each other (0 to 1)
        Float bands{Half<Float>()};
        Float turbulence{Half<Float>()};
        std::optional<BodyRings> rings;
    };
}
