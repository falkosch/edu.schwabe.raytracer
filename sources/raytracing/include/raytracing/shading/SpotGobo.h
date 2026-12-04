#pragma once

#include "../common/HDRImage.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // A gobo: an image of transmissions (linear RGB, taken within [0, 1]) that a spot light's beam passes
    // (SpotLightGeometry::gobo). A greyscale one dims the light, one with colours (stained glass) colours it too: the
    // light's spectrum takes the reflectance spectrum of the texel's colour, as of a gel.
    class SpotGobo
    {
    public:
        // Finds out whether the image has colours
        explicit SpotGobo(std::unique_ptr<const HDRImage> image) noexcept;

        [[nodiscard]] const HDRImage& getImage() const noexcept;

        // Whether any texel's channels differ
        [[nodiscard]] bool isColored() const noexcept;

    private:
        std::unique_ptr<const HDRImage> image;
        bool colored;
    };
}
