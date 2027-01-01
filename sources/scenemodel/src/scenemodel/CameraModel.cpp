#include "scenemodel/CameraModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const CameraModel& a, const CameraModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [position, lookAt, fieldOfView, sensor, palette, automaticGain, temperatureRange, device, lens] =
                a;
            const auto& [otherPosition, otherLookAt, otherFieldOfView, otherSensor, otherPalette, otherAutomaticGain,
                         otherTemperatureRange, otherDevice, otherLens] = b;
            const auto sameRange = temperatureRange.has_value() == otherTemperatureRange.has_value()
                && (!temperatureRange || allTrue(*temperatureRange == *otherTemperatureRange));
            return allTrue(position == otherPosition) && allTrue(lookAt == otherLookAt)
                && fieldOfView == otherFieldOfView && sensor == otherSensor && palette == otherPalette
                && automaticGain == otherAutomaticGain && sameRange && device == otherDevice && lens == otherLens;
        }
    }

    bool CameraModel::operator==(const CameraModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
