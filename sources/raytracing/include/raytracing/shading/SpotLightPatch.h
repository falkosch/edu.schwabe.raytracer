#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;

    // The part of a spot light's opening (LightInfo::spot, not a point emitter) through which a point sees the emitter,
    // clipped at the point's horizon: a convex polygon in the shutter's plane. Emitter and shutter are parallel unless the
    // shutter is tilted, so the emitter seen from the point projects onto the shutter's plane as the same shape, scaled
    // by h / (h + length) towards the point's foot (h the point's height over the shutter): the visible part is the 2D
    // intersection of both there. Through a lens the emitter projects from the point's image instead (a scaling again,
    // the whole shutter or nothing where the point is in focus). Rectangles intersect exactly; discs are polygons of
    // DiscEdges edges and the disc's area, a lens of two discs is built from its two arcs. A tilted shutter takes the
    // emitter's polygon projected from the point, clipped by the shutter's edges; barn doors clip by their opening
    // projected from the point. The polygon gives the light's exact irradiance without shadows (its projected solid
    // angle, Lambert's form factor, the edges 8 at a time in SIMD lanes) and the area the shadow rays spread over, which
    // end at its points. Empty for a point in front of the shutter's plane that sees nothing of the emitter, and for a
    // point behind it.
    // Its corner and triangle lists are aligned for SIMD lanes: MSVC reports the padding that takes (C4324)
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
    struct SpotLightPatch
    {
        static constexpr ASizeT DiscEdges = 32;

        // a lens's two arcs, and one more vertex where the horizon cuts the polygon
        static constexpr ASizeT MaxVertices = 2 * DiscEdges + 8;

        // the polygon in the shutter's plane: its corners in order, at origin + u * tangentU + v * tangentV relative to
        // the point, around the anchor (aligned for SIMD lanes, 8 corners at a time; finite values beyond vertexCount)
        alignas(YMM_ALIGNMENT) Float u[MaxVertices];
        alignas(YMM_ALIGNMENT) Float v[MaxVertices];
        ASizeT vertexCount;

        // the polygon's reference point relative to the point, at the anchor in the shutter's plane (along its sides
        // from its center, x and y: the center of the smaller of the emitter's image and the shutter, so that the
        // corners stay precise), the shutter's sides and its normal out of the hull
        Float4 origin;
        Float4 anchor;
        Float4 tangentU;
        Float4 tangentV;
        Float4 normal;

        // the point's height over the shutter's plane: the shadow rays end there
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

        // The distances from the point along 8 unit directions towards the opening to the shutter's plane, where the
        // shadow rays end
        Float8 shutterDistances(const Float3x8& directions) const noexcept;

        // Whether the polygon holds the point of its plane at u, v (around the shutter's center, along its sides)
        bool contains(Float pointU, Float pointV) const noexcept;

        // The point of the polygon for a highlight (Karis 2013), relative to the point: the polygon's point closest to
        // where the ray from the point in the reflected direction meets the shutter's plane
        Float4 representativePoint(const Float4& reflectedDirection) const noexcept;

    private:
        // the polygon's triangles (0, i + 1, i + 2): where each begins in the total area, and its area (in lanes: as
        // many as the corners)
        alignas(YMM_ALIGNMENT) Float triangleStarts[MaxVertices];
        alignas(YMM_ALIGNMENT) Float triangleAreas[MaxVertices];
        ASizeT triangleCount;

        // The polygon's point at u, v (around the anchor) relative to the point
        Float4 at(Float pointU, Float pointV) const noexcept;

        // Whether the polygon holds the point at u, v around the anchor
        bool containsAround(Float pointU, Float pointV) const noexcept;
    };
#ifdef _MSC_VER
#pragma warning(pop)
#endif
}
