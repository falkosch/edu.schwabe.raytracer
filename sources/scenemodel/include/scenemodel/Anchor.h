#pragma once

namespace scenemodel
{
    // The point of an object that its placement's translation puts in place
    enum class Anchor
    {
        // The center of its form
        Center,
        // The middle of its bottom, its lowest y before the rotation: to stand objects on a floor
        Bottom,
    };
}
