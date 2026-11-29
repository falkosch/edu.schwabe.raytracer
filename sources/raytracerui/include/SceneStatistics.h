#pragma once

#include <vectorization.h>

namespace raytracerui
{
    using namespace vectorization;

    // The raytracer's scene in numbers, as compiled last: its objects (glowing objects of lights included), lights,
    // faces and the KD-tree over the objects
    struct SceneStatistics
    {
        ASizeT objects{};
        ASizeT lights{};
        ASizeT faces{};
        ASizeT treeNodes{};
        ASizeT treeDepth{};
    };
}
