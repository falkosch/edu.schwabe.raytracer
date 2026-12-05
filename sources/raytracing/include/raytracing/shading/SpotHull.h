#pragma once

#include "SpotShape.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct SpotLightGeometry;

    // The mirrored inside of a spot light's hull (SpotLightGeometry::hull): its walls between the emitter's outline
    // (length behind the shutter, across the axis) and the shutter's (in its plane, tilted or not), in the spot's frame:
    // along tangentU, tangentV and the axis (x, y, z), from the shutter's center. Two discs behind an untilted shutter
    // make a cone (exact); the other luminaires the planes of the outlines' loft, a convex polyhedron: each edge of one
    // outline with the other outline's point farthest out across it (discs as polygons of DiscCorners corners, as the
    // housing's mesh has them). Rays inside trace through mirror bounces to the emitter's plane.
    struct SpotHull
    {
        static constexpr ASizeT DiscCorners = 64;

        // the shutter's normal in the spot's frame, and the emitter's outline: its half size, how far behind the
        // shutter's center it lies and its shape
        Float4 shutterNormal;
        Float4 emitterHalfSize;
        Float length;
        SpotShape emitterShape;

        // a cone: the walls' radius at the emitter and their growth per depth towards the shutter
        bool cone;
        Float emitterRadius;
        Float slope;

        // the luminaire's size, which the steps off a wall after a bounce scale with
        Float scale;

        // the planes: their outward unit normals (x, y, z) and offsets (w; n . x <= offset inside)
        std::vector<Float4, AlignedAllocator<Float4>> planes;

        // The walls of the spot's luminaire (not a point emitter)
        explicit SpotHull(const SpotLightGeometry& spot);

        // Where 8 rays (in the spot's frame: from points inside the hull or on its opening, unit directions into it) go
        // through up to maxBounces mirror bounces: a bit per lane that meets the emitter, its bounces and where it meets
        // the emitter's plane (along the tangents, from the emitter's center). A ray that leaves through the shutter's
        // plane, meets the emitter's plane beside the emitter or runs out of bounces meets nothing.
        struct Paths
        {
            UInt_32 hits;
            Float8 bounces;
            Float8 emitterU;
            Float8 emitterV;
        };

        [[nodiscard]] Paths trace(Float3x8 origins, Float3x8 directions, ASizeT maxBounces) const noexcept;
    };
}
