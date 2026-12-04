#pragma once

#include "SpotOutlineShape.h"

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The outline of a spot light's emitter or shutter: a disc of the radius or a rectangle of the size (its full size
    // along the spot's sides, u and v), the field of its shape applying
    struct SpotOutlineModel
    {
        SpotOutlineShape shape{SpotOutlineShape::Disc};
        Float radius{};
        Float2 size{static_cast<Float>(0.1)};

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const SpotOutlineModel& other) const noexcept;
    };
}
