#include "scenemodel/sensor_names.h"
#include "../stdafx.h"

#include <algorithm>

namespace scenemodel
{
    std::optional<Sensor> sensorNamed(const std::string_view name) noexcept
    {
        const auto found = std::ranges::find(SensorNames, name, &Named<Sensor>::name);
        return found != SensorNames.end() ? std::optional(found->value) : std::nullopt;
    }
}
