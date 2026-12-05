#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;
    struct FormLightGeometry;
    struct ShapeLightGeometry;
    struct SpotLightGeometry;

    // The part of a spot light's opening (LightInfo::spot, not a point emitter) through which a point sees the emitter,
    // clipped at the point's horizon: a convex polygon in the shutter's plane. Emitter and shutter are parallel unless the
    // shutter is tilted, so the emitter seen from the point projects onto the shutter's plane as the same shape, scaled
    // by h / (h + length) towards the point's foot (h the point's height over the shutter): the visible part is the 2D
    // intersection of both there. Through a lens the emitter projects from the point's image instead (a scaling again,
    // the whole shutter or nothing where the point is in focus). Rectangles intersect exactly; discs are polygons of
    // DiscEdges edges and the disc's area, a lens of two discs is built from its two arcs. A tilted shutter takes the
    // emitter's polygon projected from the point (through a lens from its image), clipped by the shutter's edges, or
    // where a lens is about in focus the shutter clipped by the emitter's edges seen through it; barn doors clip by
    // their opening projected from the point. The polygon gives the light's exact irradiance without shadows (its
    // projected solid angle, Lambert's form factor, the edges 8 at a time in SIMD lanes) and the area the shadow rays
    // spread over, which end at its points. Empty for a point in front of the shutter's plane that sees nothing of the
    // emitter, and for a point behind it.
    //
    // A disc or tube light (LightInfo::shape) lights as its outline seen from the point (a uniformly glowing convex
    // shape): the disc's polygon in its plane (the side facing the point; none behind a one-sided disc), the tube's
    // silhouette (the convex hull of its caps' polygons seen from the point) on the plane through its axis facing the
    // point, or the cap facing a point beyond it; the shadow rays end at the disc or where they enter the tube. So does
    // a convex form light (LightInfo::form): OutlineCorners of its points that lie farthest out as the point sees them,
    // on a plane through its center that faces the point; the shadow rays end where they enter the form. Its corner and
    // triangle lists are aligned for SIMD lanes: MSVC reports the padding that takes (C4324)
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

        // A mirrored hull with flat walls (SpotLightGeometry::mirrorImages): the parts of the opening through which the
        // point sees the emitter after bounces off the walls, up to MaxImageBounces of them (the emitter and the walls,
        // mirrored by the walls before, seen from the point on the opening: their projections intersected), as patches
        // of their own in the same plane and frame; empty otherwise. The light through each takes the reflectance to
        // its bounces.
        std::vector<SpotLightPatch> images;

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

        // the area of the polygon and its images, which the samples spread over
        Float totalArea;

        // the polygon's centroid relative to the point
        Float4 centroid;

        // a tube light seen from its side: its center relative to the point and the tube (whose surface the shadow rays
        // end at); none otherwise
        Float4 tubeCenter;
        const ShapeLightGeometry* tube;

        // The bounces off a mirrored hull's walls that this part's light takes: 0 for the emitter seen straight
        ASizeT bounces;

        // a form light (whose surface the shadow rays end at), its center relative to the point in origin; none
        // otherwise
        const FormLightGeometry* form;

        SpotLightPatch(const LightInfo& light, const Float4& point, const Float4& pointNormal) noexcept;

        // The points of the polygon and its images for the xi of 8 samples in [0, 1)^2, one per lane, relative to the
        // point: equal areas get equal areas of xi, the parts and their triangles side by side along x; the bounces of
        // each lane's part
        [[nodiscard]] Float3x8 samplePoints(const Float8& xiX, const Float8& xiY) const noexcept;
        Float3x8 samplePoints(const Float8& xiX, const Float8& xiY, Float8& sampleBounces) const noexcept;

        // The distances from the point along 8 unit directions towards the opening to the shutter's plane, where the
        // shadow rays end (a tube light's: where they enter the tube)
        [[nodiscard]] Float8 shutterDistances(const Float3x8& directions) const noexcept;

        // The distance along one unit direction
        [[nodiscard]] Float shutterDistance(const Float4& direction) const noexcept;

        // Whether the polygon holds the point of its plane at u, v (around the shutter's center, along its sides)
        [[nodiscard]] bool contains(Float pointU, Float pointV) const noexcept;

        // The bounces of the part (the polygon or an image) that holds the point at u, v, -1 where none does
        [[nodiscard]] int containingBounces(Float pointU, Float pointV) const noexcept;

        // The point of the polygon for a highlight (Karis 2013), relative to the point: the polygon's point closest to
        // where the ray from the point in the reflected direction meets the shutter's plane
        [[nodiscard]] Float4 representativePoint(const Float4& reflectedDirection) const noexcept;

    private:
        // the polygon's triangles (0, i + 1, i + 2): how many, where each begins in the total area, and its area (in
        // lanes: as many as the corners)
        ASizeT triangleCount;
        alignas(YMM_ALIGNMENT) Float triangleStarts[MaxVertices];
        alignas(YMM_ALIGNMENT) Float triangleAreas[MaxVertices];

        // The outline of a disc or tube light
        void shapeOutline(const LightInfo& light, const Float4& point, const Float4& pointNormal) noexcept;

        // The outline of a convex form light
        void formOutline(const LightInfo& light, const Float4& point, const Float4& pointNormal) noexcept;

        // A part of the plane of the parent patch (its frame), the polygon given around the parent's anchor
        SpotLightPatch(
            const SpotLightPatch& parent, const Float (&partU)[MaxVertices], const Float (&partV)[MaxVertices],
            ASizeT count, ASizeT partBounces, const Float4& pointNormal
        ) noexcept;

        // Clips the polygon at the point's horizon and measures it: its triangles, area, centroid and projected solid
        // angle (none for less than a triangle)
        void measure(const Float4& pointNormal) noexcept;

        // The mirror images behind the window (a part of the opening, around the shutter's center), bounce by bounce:
        // through each wall but the last one, mirrored by the walls before
        void addImages(
            const SpotLightGeometry& spot, const Float4& inShutter, const Float (&windowU)[MaxVertices],
            const Float (&windowV)[MaxVertices], ASizeT windowCount, const Float4& pointNormal
        );

        // The points of this part alone
        [[nodiscard]] Float3x8 sampleOwn(const Float8& xiX, const Float8& xiY) const noexcept;

        // The polygon's point at u, v (around the anchor) relative to the point
        [[nodiscard]] Float4 at(Float pointU, Float pointV) const noexcept;

        // Whether the polygon holds the point at u, v around the anchor
        [[nodiscard]] bool containsAround(Float pointU, Float pointV) const noexcept;
    };
#ifdef _MSC_VER
#pragma warning(pop)
#endif
}
