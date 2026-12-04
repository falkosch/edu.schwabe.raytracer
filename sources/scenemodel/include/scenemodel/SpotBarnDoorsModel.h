#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A spot light's barn doors: a rectangular opening of the size (its full size along the shutter's sides u and v)
    // the distance in front of the shutter, the flaps running to it from the shutter's bounding rectangle
    struct SpotBarnDoorsModel
    {
        Float2 size{static_cast<Float>(0.2)};
        Float distance{static_cast<Float>(0.1)};

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const SpotBarnDoorsModel& other) const noexcept;
    };
}
