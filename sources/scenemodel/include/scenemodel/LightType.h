#pragma once

namespace scenemodel
{
    enum class LightType
    {
        // A point at its position: hard shadows
        Point,
        // A glowing sphere of its radius around its position: soft shadows
        Sphere,
        // A box of its size around its position, rotated, glowing from its emitting faces: soft shadows (a softbox,
        // a light bar, a ceiling panel)
        Box,
        // A distant light like the sun, from its direction: no falloff, soft shadows by its angular radius
        Directional,
    };
}
