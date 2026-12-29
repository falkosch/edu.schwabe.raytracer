#pragma once

#include <vectorization.h>

namespace raytracer::color
{
    using namespace vectorization;

    // The temperatures (kelvins) that a thermal image shows in its palette's first and last colour: a camera's level
    // and span
    struct TemperatureSpan
    {
        Float low{};
        Float high{};

        [[nodiscard]] bool operator==(const TemperatureSpan&) const noexcept = default;
    };
}
