#pragma once

#include "SpotAngles.h"

#include <raytracing/shading/SpotLightGeometry.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // The angles of the spot's beam far from it in the plane of its axis and its side u (0) or v (1), with its tilted
    // shutter, its lens and its barn doors; without its mirrored hull's bounces, its honeycomb and its gobo. None where
    // no light leaves that way (the shutter closed, or hidden by the barn doors) or the length is 0 (a half space).
    [[nodiscard]] std::optional<SpotAngles> spotAngles(const raytracer::SpotLightGeometry& spot, ASizeT side) noexcept;
}
