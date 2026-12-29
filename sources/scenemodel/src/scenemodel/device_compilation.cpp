#include "scenemodel/device_compilation.h"
#include "../stdafx.h"

#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/heat/TemperatureScale.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/built_in_sensor.h>

namespace scenemodel
{
    namespace
    {
        using raytracer::spectral::Sensor;

        // The photocathode of a goggle's tube, across (mm)
        constexpr auto CathodeDiameter = static_cast<Float>(17.5);

        // How the tubes' noise is measured (MIL-PRF-A3256363; Chrzanowski et al. 2026): a spot of this diameter (mm)
        // and illuminance (lux), the signal through a filter of 10 Hz, which is a mean over half its reciprocal
        constexpr auto SpotDiameter = static_cast<Float>(0.2);
        constexpr auto SpotIlluminance = static_cast<Float>(1.08e-4);
        constexpr auto SpotTime = static_cast<Float>(0.05);

        // An objective of f/1.2 that lets four fifths of the light pass, as goggles have: 1 lux on a white surface is
        // this much on the photocathode
        constexpr auto ObjectiveShare = static_cast<Float>(0.8 / (4 * 1.2 * 1.2));

        // A sixth of the electrons bounce off the channel plate first: a halo of a fifth of what stays
        constexpr auto HaloShare = static_cast<Float>(1.0 / 6);

        // The deviation of a spot per the finest line pair: at that many a Gaussian spot leaves 3 % of their contrast
        // (exp(-2 (pi deviation / pair)^2)), the least that shows
        constexpr auto SpotPerPair = static_cast<Float>(0.42);

        // A microbolometer's lens of f/1 blurs a point to a spot of about a pixel (12 um): its diffraction at 10 um.
        // The spot's deviation in pixels
        constexpr auto LensBlur = static_cast<Float>(0.4);

        // How bright the sensor has light of 2856 K (illuminant A) of the luminance 1
        [[nodiscard]] Float brightnessOfTungsten(const raytracer::spectral::SensorResponse& response)
        {
            constexpr auto Contexts = 16;
            const auto light = raytracer::LightInfo::illuminantA(One<Float>());
            const auto& range = response.getRange();
            auto signal = Zero<Float>();
            auto flat = Zero<Float>();
            for (auto index = 0; index < Contexts; ++index)
            {
                const auto place = (static_cast<Float>(index) + Half<Float>()) / static_cast<Float>(Contexts);
                const auto wavelengths = raytracer::spectral::wavelengthsAt(range.heroAt(place), range);
                const auto power = raytracer::sampleEmitter(light, wavelengths, range.step(), range);
                const auto responses = response.responsesAt(wavelengths).front();
                signal += horizontalSum(power.data * responses);
                flat += horizontalSum(responses);
            }
            return signal / flat;
        }

        [[nodiscard]] raytracer::DeviceLook intensifierLook(
            const DeviceModel& device, const Sensor sensor, const Float whiteIlluminance
        )
        {
            raytracer::DeviceLook look;
            look.haloRadius = Half<Float>() * device.haloDiameter / CathodeDiameter;
            look.haloShare = look.haloRadius > Zero<Float>() ? HaloShare : Zero<Float>();
            look.screenBlur = device.resolution > Zero<Float>()
                ? SpotPerPair / (device.resolution * CathodeDiameter)
                : Zero<Float>();
            look.roundWindow = device.roundWindow;

            // the noise tells the electrons: a mean of so many varies by their root
            const auto spotRadius = Half<Float>() * SpotDiameter / CathodeDiameter;
            const auto electronsPerSpot = device.signalToNoise * device.signalToNoise;
            const auto perLuxSecond =
                electronsPerSpot / (Pi<Float>() * spotRadius * spotRadius * SpotTime * SpotIlluminance);
            look.electrons =
                perLuxSecond * device.exposureTime * photocathodeIlluminance(sensor, whiteIlluminance);
            return look;
        }

        [[nodiscard]] raytracer::DeviceLook thermalLook(
            const DeviceModel& device, const raytracer::TemperatureScale& temperatures
        )
        {
            constexpr auto Kelvin = static_cast<Float>(303.15);
            constexpr auto PerDegree = static_cast<Float>(1e-3);
            raytracer::DeviceLook look;
            look.detectorPixels = device.pixels;
            look.lensBlur = device.pixels > Zero<Float>() ? LensBlur / device.pixels : Zero<Float>();
            look.noise = device.noise * PerDegree
                * (temperatures.signal(Kelvin + Half<Float>()) - temperatures.signal(Kelvin - Half<Float>()));
            return look;
        }
    }

    bool isIntensifier(const Sensor sensor) noexcept
    {
        return sensor == Sensor::MultialkaliIntensifier || sensor == Sensor::GalliumArsenideIntensifier;
    }

    bool hasDevice(const Sensor sensor) noexcept
    {
        return isIntensifier(sensor) || sensor == Sensor::Thermal;
    }

    Float photocathodeIlluminance(const Sensor sensor, const Float whiteIlluminance)
    {
        const auto response = raytracer::spectral::builtInSensor(sensor);
        const auto tungsten = response ? brightnessOfTungsten(*response) : Zero<Float>();
        // a signal of 1 is a light of the same power at every wavelength and the luminance 1; tungsten's does more
        return tungsten > Zero<Float>() ? whiteIlluminance * ObjectiveShare / tungsten : Zero<Float>();
    }

    std::optional<raytracer::DeviceLook> compileDevice(const CameraModel& camera, const Float whiteIlluminance)
    {
        if (!camera.device || !hasDevice(camera.sensor))
        {
            return std::nullopt;
        }
        if (isIntensifier(camera.sensor))
        {
            return intensifierLook(*camera.device, camera.sensor, whiteIlluminance);
        }
        const auto response = raytracer::spectral::builtInSensor(camera.sensor);
        return thermalLook(*camera.device, *response->getTemperatures());
    }
}
