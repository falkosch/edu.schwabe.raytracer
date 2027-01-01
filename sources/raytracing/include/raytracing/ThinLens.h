#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A thin lens in the pinhole's place (Cook 1986, "Stochastic Sampling in Computer Graphics", 5.2): what lies at
    // its focus distance is sharp, everything else blurs into the shape of its opening. Lengths in the scene's units.
    // The default is none: a pinhole.
    struct [[nodiscard]] ThinLens
    {
        // The focal length per the opening's diameter; 0: no lens
        Float fNumber{};

        // How far from the camera the plane lies that is in focus, along the viewing direction
        Float focusDistance{};

        // The width of the sensor that takes the image's width. With the field of view it gives the sensor's distance
        // from the lens, and that with the focus distance the focal length: the image shows the same part of the scene
        // wherever the focus lies
        Float sensorWidth{};

        // The opening's blades: a regular polygon with its corners on the opening's circle; below 3 a circle
        UInt_32 blades{};

        // Whether the opening's edge bends the light (diffractImage): the rays around what is far brighter than the
        // rest of the image
        bool diffracts{};

        // How many of the scene's units a metre has: the wavelengths' size against the opening's
        Float unitsPerMeter{One<Float>()};

        [[nodiscard]] bool isOpen() const noexcept
        {
            return fNumber > Zero<Float>() && focusDistance > Zero<Float>() && sensorWidth > Zero<Float>();
        }

        // The focal length for a sensor that far behind the lens: 1 / f = 1 / sensor's distance + 1 / focus distance
        [[nodiscard]] Float focalLength(const Float sensorDistance) const noexcept
        {
            return sensorDistance * focusDistance / (sensorDistance + focusDistance);
        }

        // The opening's radius for a sensor that far behind the lens
        [[nodiscard]] Float openingRadius(const Float sensorDistance) const noexcept
        {
            return Half<Float>() * focalLength(sensorDistance) / fNumber;
        }

        // What DiffractionKernel's phases are per a wavelength in nanometres, for an image of so many columns: 2 pi
        // times the opening's radius times a pixel's width per the sensor's distance, in nanometres
        [[nodiscard]] Float pixelPhase(const Float sensorDistance, const ASizeT columns) const noexcept
        {
            constexpr auto NanometersPerMeter = static_cast<Float>(1e9);
            const auto pixelWidth = sensorWidth / static_cast<Float>(columns);
            return Two<Float>() * Pi<Float>() * openingRadius(sensorDistance) * pixelWidth
                / (sensorDistance * unitsPerMeter) * NanometersPerMeter;
        }

        [[nodiscard]] bool operator==(const ThinLens&) const noexcept = default;
    };
}
