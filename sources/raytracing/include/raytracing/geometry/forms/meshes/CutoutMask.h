#pragma once

#include "../../../common/ImageChannel.h"

#include <vectorization.h>

#include <span>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Where a mesh's facets of one material are there and where they are cut out (leaves and needles as cards): an
    // image of opacities by the facets' texture coordinates, repeated. A byte per texel (a 1k image 1 MB).
    class CutoutMask final
    {
    public:
        // glTF's alpha cutoff
        static constexpr auto DefaultThreshold = static_cast<Float>(0.5);

        // The texels' opacities from 0 (cut out) to 255, row by row from the bottom, width * height of them; a point
        // is cut out where the opacity between the texels around it lies below the threshold (0 to 1)
        CutoutMask(ASizeT width, ASizeT height, std::vector<UInt_8> opacities, Float threshold = DefaultThreshold);

        // Of an image as loadCodedImage gives it with its alpha (4 bytes per texel: blue, green, red, alpha), by one
        // of its channels; All: its alpha where that isn't 255 everywhere, else its luminance
        [[nodiscard]] static CutoutMask ofImage(
            ASizeT width, ASizeT height, std::span<const unsigned char> bgra, ImageChannel channel,
            Float threshold = DefaultThreshold
        );

        // Whether the surface is there at the texture coordinates (u and v in x and y); also where they are no numbers
        [[nodiscard]] bool covers(const Float4& texCoords) const noexcept;

        // Whether any texel lies below the threshold: a mask that cuts nothing out needn't be asked
        [[nodiscard]] bool cutsAnything() const noexcept;

    private:
        // width, height, width, height
        Float4 resolutionf;
        Int4 resolutioni;
        // the threshold in the opacities' units
        Float limit;
        std::vector<UInt_8> opacities;
    };
}
