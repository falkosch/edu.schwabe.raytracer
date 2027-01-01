#pragma once

#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // The lens of a camera, as a photographer sets it: what isn't in focus blurs into discs of its opening's shape.
    // A camera without one is a pinhole, which shows everything sharp
    struct LensModel
    {
        // The focal length per the opening's diameter: the smaller, the wider the opening and the stronger the blur
        Float fNumber{static_cast<Float>(2.8)};

        // How far from the camera the plane lies that is in focus, in the scene's units; none: the look-at point's
        // distance
        std::optional<Float> focusDistance{};

        // The width in millimetres of the sensor that takes the image's width (36: a 35 mm film's frame). With the
        // field of view it gives the focal length, and that with the f-number the opening
        Float sensorWidth{static_cast<Float>(36)};

        // The blades of the opening: the corners of the discs that lights out of focus blur into; below 3 a circle
        UInt_32 blades{};

        // Whether the opening's edge bends the light: the rays around bright lights, as many as the blades (twice as
        // many for an odd number), or a round opening's glow. As strong as the opening, the sensor and the scene's
        // size make it
        bool diffraction{true};

        [[nodiscard]] bool operator==(const LensModel&) const noexcept = default;
    };
}
