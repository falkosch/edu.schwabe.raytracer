#include "scenemodel/lens_compilation.h"
#include "../stdafx.h"

#include "scenemodel/camera_compilation.h"

namespace scenemodel
{
    namespace
    {
        constexpr auto MillimetersPerMeter = static_cast<Float>(1000);
    }

    raytracer::ThinLens compileLens(const CameraModel& camera, const Float unitsPerMeter) noexcept
    {
        auto lens = raytracer::ThinLens();
        if (!camera.lens)
        {
            return lens;
        }
        lens.fNumber = camera.lens->fNumber;
        lens.focusDistance = camera.lens->focusDistance.value_or(lookAtDistance(camera));
        lens.sensorWidth = camera.lens->sensorWidth / MillimetersPerMeter * unitsPerMeter;
        lens.blades = camera.lens->blades;
        lens.diffracts = camera.lens->diffraction;
        lens.unitsPerMeter = unitsPerMeter;
        return lens.isOpen() ? lens : raytracer::ThinLens();
    }

    Float focalLength(const CameraModel& camera, const Float unitsPerMeter, const Float aspect) noexcept
    {
        const auto lens = compileLens(camera, unitsPerMeter);
        if (!lens.isOpen())
        {
            return Zero<Float>();
        }
        const auto halfAngle = Half<Float>() * camera.fieldOfView * Pi<Float>() / static_cast<Float>(180);
        const auto sensorDistance = Half<Float>() * lens.sensorWidth / (aspect * std::tan(halfAngle));
        return lens.focalLength(sensorDistance) / unitsPerMeter * MillimetersPerMeter;
    }
}
