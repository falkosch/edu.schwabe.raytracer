#pragma once

#include "raytracing/shading/PhotometricSolidKind.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A luminous opening with a height (a box with luminous sides, a cylinder, a sphere or a spheroid), by the area it
    // shows towards a direction: what its flat faces show (each face's area times the cosine to it) plus what its
    // round part shows (the root of a quadratic of the direction). Every point of it that a direction sees sends the
    // same radiance there, the profile's intensity per that area: far away the light is the profile's. In the
    // light's frame: x along its side u (the profile's plane C = 0), y along its axis, z along its side v.
    struct [[nodiscard]] PhotometricSolid
    {
        // the areas of the flat faces across u, the axis and v (w 0)
        Float4 faces;

        // the round part's squared areas seen along u, the axis and v (w 0)
        Float4 squares;

        // the area seen along the axis, which the light's emittance is the peak intensity per
        Float referenceArea;

        // the least area seen from anywhere
        Float leastArea;

        // The solid of a kind (not None) with its half sizes along u, the axis and v (above 0)
        [[nodiscard]] static PhotometricSolid of(PhotometricSolidKind kind, const Float4& halfSizes) noexcept;

        // The areas seen along 8 unit directions, by their components along u, the axis and v
        [[nodiscard]] Float8
        projectedAreas(const Float8& alongU, const Float8& alongAxis, const Float8& alongV) const noexcept;
    };
}
