#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A point of the curved surface that a hit's smoothed normals tell of, off the flat facet that stands for it: where
    // the light arrives (ObjectGeometry::smoothPointAt)
    struct SmoothPoint
    {
        // In the object's space and in the scene
        Float4 msVertex;
        Float4 vertex;

        // The unit normal there, without the bumps of a normal map or channel: of the form's in the object's space, of
        // the object's in the scene
        Float4 normal;
    };
}
