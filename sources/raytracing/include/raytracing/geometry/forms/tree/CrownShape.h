#pragma once

namespace raytracer
{
    // How long the branches on a trunk are by their height, which gives a crown its outline (Weber and Penn 1995)
    enum class CrownShape
    {
        // Longest at the bottom: a conifer
        Cone,
        // Longest in the middle
        Sphere,
        // Longest at the bottom, round above
        Hemisphere,
        // As long everywhere
        Cylinder,
        // Half as long at the top as at the bottom
        TaperedCylinder,
        // Longest low in the crown, pointed at both ends
        Flame,
        // Longest at the top: an umbrella
        InverseCone,
        // A flame's, but half as long at its ends
        BluntFlame,
    };
}
