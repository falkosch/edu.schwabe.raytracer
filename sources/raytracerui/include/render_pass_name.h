#pragma once

#include <raytracing/RenderProgress.h>

namespace raytracerui
{
    // What the Metrics panel calls a render's pass while it runs ("first round")
    [[nodiscard]] const char* renderPassName(raytracer::RenderProgress::Pass pass) noexcept;
}
