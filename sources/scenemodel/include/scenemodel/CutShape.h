#pragma once

namespace scenemodel
{
    // What tells the volume that is cut out of a landscape (LandscapeCutModel)
    enum class CutShape
    {
        // A solid of its own, placed in the landscape
        Solid,

        // Objects of the scene by their names: the box around all of them
        Objects,
    };
}
