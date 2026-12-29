#pragma once

#include "raytracing/shading/Shader.h"

#include <vectorization.h>

#include <memory>
#include <optional>

namespace raytracer
{
    using namespace vectorization;

    class ObjectShader;
    struct FacetIntersection;

    // An object's temperature for a thermal camera
    struct ObjectTemperature
    {
        // The kelvins it is held at, by a heater, a body, an ice cube. None: what it settles at in the air, warmed by
        // the light it absorbs and by its surroundings (SurfaceBalance)
        std::optional<Float> kelvin;

        // Where given, the kelvins above are those behind the surface, and so much passes through to it per square
        // metre and kelvin (W / (m^2 K)): a house's wall, a cup. The surface settles between them and the air
        std::optional<Float> conductance;

        // The watts per square metre that a lamp heats itself by, per lux of HeatSurroundings::illuminance
        Float power{};

        // A pattern over the surface that adds up to the span to the temperature (the sample's x times the span; may be
        // null: even)
        std::unique_ptr<const Shader<ObjectShader, FacetIntersection, Float4>> pattern;
        Float span{};
    };
}
