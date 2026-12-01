#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;

    // The part of a spot light's emitter (LightInfo::spot, not a point emitter) that a point sees through the shutter,
    // clipped at the point's horizon: a convex polygon in the emitter's plane. Emitter and shutter are parallel, so the
    // shutter seen from the point projects onto the emitter's plane as the same shape, scaled by (h + length) / h and
    // shifted by -length / h times the point's offset from the axis (h the point's height over the shutter): the
    // visible part is the 2D intersection of both there. Rectangles intersect exactly; discs are polygons of DiscEdges
    // edges and the disc's area, a lens of two discs is built from its two arcs. The polygon gives the light's exact
    // irradiance without shadows (its projected solid angle, Lambert's form factor, the edges 8 at a time in SIMD lanes)
    // and the area the shadow rays spread over. Empty for a point in front of the shutter's plane that sees nothing of
    // the emitter, and for a point behind it.
    struct SpotLightPatch
    {
        static constexpr ASizeT DiscEdges = 32;

        // a lens's two arcs, and one more vertex where the horizon cuts the polygon
        static constexpr ASizeT MaxVertices = 2 * DiscEdges + 8;

        // the polygon in the emitter's plane: its corners in order, at origin + u * tangentU + v * tangentV relative to
        // the point
        Float u[MaxVertices];
        Float v[MaxVertices];
        ASizeT vertexCount;

        // the emitter's center relative to the point, the spot's tangents and its axis, the emitter's normal (towards
        // the shutter)
        Float4 origin;
        Float4 tangentU;
        Float4 tangentV;
        Float4 normal;

        // the point's height over the shutter's plane along the axis: the shadow rays end at the shutter
        Float height;

        Float area;

        // irradiance per radiance: the integral of the cosine to the point's normal over the polygon's solid angle
        Float projectedSolidAngle;

        // the polygon's centroid relative to the point
        Float4 centroid;

        SpotLightPatch(const LightInfo& light, const Float4& point, const Float4& pointNormal) noexcept;

        // The points of the polygon for the xi of 8 samples in [0, 1)^2, one per lane, relative to the point: equal
        // areas of the polygon get equal areas of xi, its triangles side by side along x
        Float3x8 samplePoints(const Float8& xiX, const Float8& xiY) const noexcept;

        // The distances from the point along 8 unit directions towards the emitter to the shutter's plane, where the
        // shadow rays end
        Float8 shutterDistances(const Float3x8& directions) const noexcept;

        // Whether the polygon holds the point of its plane at u, v (around the emitter's center, along the tangents)
        bool contains(Float pointU, Float pointV) const noexcept;

        // The point of the polygon for a highlight (Karis 2013), relative to the point: the polygon's point closest to
        // where the ray from the point in the reflected direction meets the emitter's plane
        Float4 representativePoint(const Float4& reflectedDirection) const noexcept;

    private:
        // the polygon's triangles (0, i + 1, i + 2): where each begins in the total area, and its area
        Float triangleStarts[MaxVertices - 2];
        Float triangleAreas[MaxVertices - 2];
        ASizeT triangleCount;

        // The polygon's point at u, v relative to the point
        Float4 at(Float pointU, Float pointV) const noexcept;
    };
}
