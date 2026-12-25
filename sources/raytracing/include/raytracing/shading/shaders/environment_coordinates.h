#pragma once

#include "EnvironmentProjection.h"

#include <vectorization.h>

namespace raytracer
{
    // Texture coordinates (u, v, 0, 0) in [0, 1] of the unit direction in an environment image of the projection.
    // horizonRadius is the radius of the horizon in the image for AllSkyFisheye; the other projections ignore it.
    Float4 environmentCoordinates(
        EnvironmentProjection projection, const Float4& direction, Float horizonRadius = Half<Float>()
    ) noexcept;

    // The footprint in these coordinates of a cone of the angle spread (radians) around the direction: two conjugate
    // diameters of its ellipse, (u1, v1, u2, v2), as HDRImage::sampleFiltered takes them. Where a projection pulls a
    // direction apart into a line or a circle (a map's poles, the rim of a disc), it stays as short as an ellipse can
    // follow it
    Float4 environmentFootprint(
        EnvironmentProjection projection, const Float4& direction, Float spread, Float horizonRadius = Half<Float>()
    ) noexcept;
}
