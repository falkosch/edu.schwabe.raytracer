#pragma once

#include "SpotOutlineShape.h"
#include "Vector2.h"

namespace scenemodel
{
    using namespace vectorization;

    // The outline of a spot light's emitter or shutter: a disc of the radius or a rectangle of the size (its full size
    // along the spot's sides, u and v), the field of its shape applying
    struct SpotOutlineModel
    {
        SpotOutlineShape shape{SpotOutlineShape::Disc};
        Float radius{};
        Vector2 size{0.1f, 0.1f};

        bool operator==(const SpotOutlineModel& other) const = default;
    };
}
