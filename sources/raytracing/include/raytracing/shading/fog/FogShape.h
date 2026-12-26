#pragma once

namespace raytracer
{
    // What bounds a volume of fog (FogVolume): nothing, a box, an ellipsoid or a solid form (CSG forms and closed
    // meshes among them)
    enum class FogShape
    {
        Everywhere,
        Box,
        Ellipsoid,
        Form
    };
}
