#pragma once

namespace raytracer
{
    // What a storm made of a tree
    enum class TreeFall
    {
        // It stands, whole or not
        Standing,
        // Its trunk broke: what was above hangs from the break to the ground, or lies beside the stump
        Snapped,
        // It lies with its roots torn out of the ground, a plate of earth between them
        Uprooted,
    };
}
