#pragma once

namespace raytracer
{
    // The shape of a disc or tube light (ShapeLightGeometry)
    enum class ShapeLightKind
    {
        // a disc across the axis, glowing from its front (along the axis) or from both sides
        Disc,
        // a closed cylinder along the axis, glowing from its side and its caps
        Tube,
    };
}
