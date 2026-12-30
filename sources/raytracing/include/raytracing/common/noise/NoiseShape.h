#pragma once

namespace raytracer
{
    // What each octave of an OctaveNoise makes of the noise
    enum class NoiseShape
    {
        // hills and hollows alike
        Smooth,
        // sharp ridges between round valleys (the noise's absolute value, turned over)
        Ridged,
    };
}
