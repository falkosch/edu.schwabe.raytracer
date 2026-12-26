#pragma once

namespace raytracerui
{
    // What the scene explorer has selected
    enum class SelectionKind
    {
        None,
        Light,
        Object,
        // a portal of the background's (an environment image's or a sky's), by its index among them
        Portal,
        // a fog of the scene, by its index among them
        Fog,
    };
}
