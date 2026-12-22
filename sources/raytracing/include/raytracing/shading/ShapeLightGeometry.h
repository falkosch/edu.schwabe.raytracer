#pragma once

#include "ShapeLightKind.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The shape of a disc or tube light (LightInfo::shape) around the light's position, Lambertian: a disc of the radius
    // across the axis (its normal: its front, which it glows from, or both sides), or a tube, a closed cylinder of the
    // radius halfLength each way along the axis, glowing from its side and its caps. Its sides run along tangentU and
    // tangentV (u x v = axis). The light's emittance is its radiance. A uniformly glowing convex shape lights a point as
    // its outline seen from there does (SpotLightPatch: the disc, the tube's silhouette). A rectangle or an ellipse
    // across the axis, the radius each way along tangentU and halfLength each way along tangentV, glows as the disc
    // does: the opening of a photometric light with a size (LightInfo::photometric with a shape), whose radiance
    // follows its profile by the direction.
    struct ShapeLightGeometry
    {
        Float4 axis;
        Float4 tangentU;
        Float4 tangentV;
        Float radius;
        Float halfLength;
        ShapeLightKind kind;
        bool twoSided;

        // A disc of radius 0.1 facing down, glowing from its front
        ShapeLightGeometry() noexcept;

        // The area that glows: the disc's, the rectangle's or the ellipse's (both of its sides for a two-sided one),
        // the tube's side and caps
        [[nodiscard]] Float emittingArea() const noexcept;

        // Half the shape's longest extent, along it: the tube's half length along its axis, a radius across it, half
        // the rectangle's longer side, the ellipse's longer half axis
        [[nodiscard]] Float4 longestHalfExtent() const noexcept;

        // The radius of a sphere around the light's position that holds the shape
        [[nodiscard]] Float boundingRadius() const noexcept;

        // The distances along 8 rays from a point outside the tube (relative to its center) in unit directions to
        // where they enter it, infinite where they miss it
        [[nodiscard]] Float8 tubeEntries(const Float4& fromCenter, const Float3x8& directions) const noexcept;

        // Whether a point (relative to the light's position) lies on the shape's glowing surface, within the tolerance,
        // and glows towards a ray in the direction there (a one-sided disc from its front only)
        [[nodiscard]] bool glowsAt(const Float4& fromCenter, const Float4& direction, Float tolerance) const noexcept;
    };
}
