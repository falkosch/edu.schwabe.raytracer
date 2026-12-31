#pragma once

namespace raytracer
{
    // How branches or leaves stand around what they grow on
    enum class BranchArrangement
    {
        // On all sides, each turned by an angle against the one before
        Around,
        // To the left and the right by turns, in the plane across the upper side: a fir's twigs, a fern's leaflets
        Flat,
    };
}
