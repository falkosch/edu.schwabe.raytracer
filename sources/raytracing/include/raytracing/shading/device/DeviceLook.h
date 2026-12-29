#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // What a device adds to the image that its sensor alone would see (deviceImage): its lens, its noise, how finely it
    // sees, the halos around bright lights and its round window. In the order in which it adds them, each off at 0.
    // Lengths are shares of the image's shorter side, which stands for the detector's
    struct DeviceLook
    {
        // How far from its place an electron lands at most that the detector scatters, and how many of them it
        // scatters: the halo around a bright light (HaloKernel)
        Float haloRadius{};
        Float haloShare{};

        // The deviation of the spot that the lens makes of a point: a share of the longer side, as detectorPixels
        Float lensBlur{};

        // How many electrons a signal of 1 frees on the square over the shorter side while the image is taken: the
        // fewer, the more the image is made of single flashes (photonCounts). 0: more than anybody could tell
        Float electrons{};

        // How many pixels the detector has along the longer side, each the mean of what falls on it, shown with smooth
        // steps between them; 0, or more than the image has: the image's own
        Float detectorPixels{};

        // The deviation of the noise of one of these pixels, as a signal (0 without detectorPixels)
        Float noise{};

        // The deviation of the spot that a flash makes on the screen
        Float screenBlur{};

        // Whether the image is seen through a round window, as wide as the shorter side, black around it
        bool roundWindow{};

        [[nodiscard]] bool operator==(const DeviceLook&) const noexcept = default;
    };
}
