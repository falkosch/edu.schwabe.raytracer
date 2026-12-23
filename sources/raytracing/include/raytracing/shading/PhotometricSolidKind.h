#pragma once

namespace raytracer
{
    // The solid a luminous opening with a height is, by LM-63's shapes
    enum class PhotometricSolidKind
    {
        // flat across the axis: an opening without a height
        None,
        // a rectangle with luminous sides
        Box,
        // a circle or an ellipse with a height: a cylinder standing along the axis
        Cylinder,
        // a sphere or a spheroid
        Ellipsoid,
        // a cylinder lying along the opening's length (the plane C = 0), its cross-section the width and the height
        CylinderAlongLength,
        // one lying along the width, its cross-section the length and the height
        CylinderAlongWidth,
    };
}
