#pragma once

#include "raytracing/common/LaneBlocks.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A convex polygon in a plane, as the lights' patches build, clip and measure it (SpotLightPatch): its corners in
    // order, component-wise in blocks of 8 lanes, and how many there are (finite values in the lanes beyond them).
    // Aligned for the lanes: MSVC reports the padding that takes (C4324)
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
    struct LightPolygon
    {
        // a disc as a polygon
        static constexpr ASizeT DiscEdges = 32;

        // a lens's two arcs, and one more vertex where the horizon cuts the polygon
        static constexpr ASizeT MaxVertices = 2 * DiscEdges + 8;

        // a value per corner, in blocks of 8 lanes
        using CornerLanes = LaneBlocks<MaxVertices>;

        CornerLanes u;
        CornerLanes v;
        ASizeT vertexCount;

        // no corners
        LightPolygon() noexcept : u(), v(), vertexCount()
        {
        }
    };
#ifdef _MSC_VER
#pragma warning(pop)
#endif
}
