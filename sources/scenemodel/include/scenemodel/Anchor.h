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
        // Its bottom, as high above the ground of the scene's landscapes there as the translation says: to stand
        // objects on a landscape, whatever its seed. Above y = 0 where there is no landscape. An object's alone, not a
        // CSG operand's
        Ground,
    };
}
