#pragma once

namespace raytracer::spectral
{
    // What a render sees the scene with (builtInSensor): a human observer, or a device that makes other wavelengths
    // visible
    enum class Sensor
    {
        // The CIE 1931 observer: 380 to 780 nm, in colour
        Observer,

        // A silicon camera without its infrared cut filter, 350 to 1100 nm, one channel
        Silicon,

        // That camera behind an infrared filter (a long pass at 720 nm)
        Infrared,

        // A camera of three bands, green, red and near infrared, shown as blue, green and red
        ColorInfrared,

        // Colour infrared film behind its yellow filter, whose three layers overlap
        ColorInfraredFilm,

        // The multialkali photocathode of an image intensifier of generation 2
        MultialkaliIntensifier,

        // The gallium arsenide photocathode of an image intensifier of generation 3
        GalliumArsenideIntensifier,

        // The silicon camera behind an ultraviolet pass filter, 310 to 400 nm
        Ultraviolet,
        // A thermal camera (a microbolometer), 8 to 14 micrometres: what objects emit by their temperature, no light
        Thermal
    };
}
