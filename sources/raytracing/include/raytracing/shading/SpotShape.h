#pragma once

namespace raytracer
{
    // The shape of a spot light's emitter or shutter (SpotLightGeometry)
    enum class SpotShape
    {
        // a disc of a radius
        Disc,
        // a rectangle of a half size along each of the spot's tangents
        Rectangle,
    };
}
