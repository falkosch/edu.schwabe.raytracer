#pragma once

namespace scenemodel
{
    // What rays that leave the scene see
    enum class BackgroundKind
    {
        // One colour
        Color,
        // An environment image around the scene
        Environment,
        // A clear sky with its sun (Hosek and Wilkie), stars, or space without air
        Sky,
    };
}
