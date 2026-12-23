#pragma once

#include "raytracing/shading/PhotometricSolidKind.h"
#include "PhotometricOutline.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The luminous opening of an LM-63 file's luminaire, in metres: its outline seen along the luminaire's axis (type
    // C's nadir; LM-63's photometric zero), centred on it, and how far it reaches along the axis. The file's width,
    // length and height tell it by their signs: positive ones a squared off shape, two negative ones a round one in
    // their plane (LM-63-2002, table 1 and annex D: a rectangle, with a height one with luminous sides; a circle or an
    // ellipse, with a height a vertical cylinder, with a negative one a sphere or a spheroid; one negative extent
    // across the axis with a negative height a lying cylinder, a rectangle seen along the axis; no length with a
    // negative width and height a circle that stands along the axis, nothing across it). Before 2002 one negative
    // extent made it round (LM-63-1995, by Ashdown's "Parsing the IESNA LM-63 photometric data file": a negative
    // width without a length a circle of that diameter, with a height a vertical cylinder or a sphere; a negative
    // width or length with the other an ellipse along the positive one; a negative height without a width or without
    // a length a lying cylinder of that diameter along the other), so three of 2002's forms meant other shapes: the
    // file's version decides. A light with a size takes the outline, flat across the axis, or with a height the
    // solid (PhotometricSolidKind).
    struct PhotometricOpening
    {
        PhotometricOutline outline{PhotometricOutline::None};

        // The outline's extents along the plane C = 0 (LM-63's length: along the photometric horizontal) and across it
        // (its width); 0 without an outline
        Float length{};
        Float width{};

        // How far the opening reaches along the axis (the magnitude of the file's height)
        Float height{};

        // The solid it is with that height: none without one
        PhotometricSolidKind solid{PhotometricSolidKind::None};

        // The opening of a file's width, length and height in its units (metres per unit), by the conventions since
        // LM-63-2002 or those before
        [[nodiscard]] static PhotometricOpening
        of(Float width, Float length, Float height, Float metresPerUnit, bool since2002) noexcept;
    };
}
