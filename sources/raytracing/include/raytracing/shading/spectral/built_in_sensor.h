#pragma once

#include "Sensor.h"
#include "SensorResponse.h"

#include <memory>

namespace raytracer::spectral
{
    // The sensor's response, built once for all renders (the pointer owns nothing: the responses live as long as the
    // program); null for the observer, whose colour matching functions the contexts have without it
    [[nodiscard]] std::shared_ptr<const SensorResponse> builtInSensor(Sensor sensor) noexcept;
}
