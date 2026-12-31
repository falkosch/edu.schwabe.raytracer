#pragma once

#include <raytracing/geometry/forms/landscape/GroundPit.h>
#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A tree of its own that a storm fells and that stands on a landscape's ground: the index of its object in the
    // model and, in the landscape's space, what decides how it comes to lie: its length, how far its crown reaches,
    // how far its trunk stays from others, the wind's way in degrees from +x towards +z, and the pit that its roots
    // leave where it stood (of the radius 0 for one that breaks)
    struct FallingTree
    {
        ASizeT object{};
        Float length{};
        Float crownRadius{};
        Float distance{};
        Float direction{};
        raytracer::GroundPit pit;

        [[nodiscard]] bool operator==(const FallingTree&) const = default;
    };
}
