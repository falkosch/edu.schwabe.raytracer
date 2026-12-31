#pragma once

namespace scenemodel
{
    // What tells where a landscape's clearing lies (ClearingModel)
    enum class ClearingShape
    {
        // A rectangle by its middle, sides and turn
        Rectangle,

        // A disc by its middle and radius
        Disc,

        // The corners of an outline
        Outline,

        // Objects of the scene by their names: around all of them
        Objects,
    };
}
