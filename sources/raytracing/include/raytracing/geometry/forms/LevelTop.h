#pragma once

#include "Form.h"

#include <optional>

namespace raytracer
{
    using namespace vectorization;

    // The flat top of a form that is as wide below it: what a vessel of water shows when it is still (WavyForm)
    struct LevelTop
    {
        enum class Kind
        {
            // a plane: without an edge or a ground
            Endless,
            // a box, a cylinder, a prism
            Prism,
            // a disc: nothing below it
            Sheet
        };

        Kind kind;
        // The axis of the form's space that is upright, a unit vector, and the heights along it of the top and of the
        // ground below it (as high for a sheet or a plane)
        Float4 up;
        Float height;
        Float bottom;

        // Of a form whose top faces up, along the unit vector in its own space; none for any other one: leaning, round
        // or narrower below
        [[nodiscard]] static std::optional<LevelTop> of(const Form& form, const Float4& up) noexcept;
    };
}
