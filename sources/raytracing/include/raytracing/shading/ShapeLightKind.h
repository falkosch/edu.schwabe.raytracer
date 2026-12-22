#pragma once

namespace raytracer
{
    // The shape of a disc or tube light, or of a photometric light's opening (ShapeLightGeometry)
    enum class ShapeLightKind
    {
        // a disc across the axis, glowing from its front (along the axis) or from both sides
        Disc,
        // a closed cylinder along the axis, glowing from its side and its caps
        Tube,
        // a rectangle across the axis, glowing as the disc does
        Rectangle,
        // an ellipse across the axis, glowing as the disc does
        Ellipse,
    };
}
