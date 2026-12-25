#pragma once

#include "../SurfaceDifferentials.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The angles of a point on a tube around the y axis, by the surface's unit normal there and the unit direction from
    // the axis to the tube's center (y 0): how far the tube has turned around the axis from -z towards +x (lane x), the
    // way around the tube from its side away from the axis up (y), both from -pi to pi, and how far the normal leans
    // along the tube (z), as on its ends
    Float4 tubeAngles(const Float4& normal, const Float4& outwards) noexcept;

    // The toroidal texture coordinates: u (broadcast), the way along the tube, and v, the way around it by its angles,
    // from the side to the axis over the bottom, the side away from it (0.5) and the top
    Float4 tubeCoordinates(const Float4& u, const Float4& angles) noexcept;

    // How the texture coordinates and the normal vary at such a point: around the tube by its radius, along it by the
    // radius that its center line turns with (Infinity where it is straight), alongPerUnit how much u grows per unit
    // along the center line. Beyond a tube's ends (atEnd: where the normal leans along it) on the spheres there
    [[nodiscard]] SurfaceDifferentials tubeDifferentials(
        const Float4& normal, const Float4& outwards, Float tubeRadius, Float majorRadius, Float alongPerUnit,
        bool atEnd = false
    ) noexcept;
}
