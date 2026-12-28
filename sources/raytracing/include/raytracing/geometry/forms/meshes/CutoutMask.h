#pragma once

#include "../../../common/ImageChannel.h"
#include "TexelLevel.h"

#include <vectorization.h>

#include <span>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Where a mesh's facets of one material are there and where they are cut out (leaves and needles as cards): an
    // image of opacities by the facets' texture coordinates, repeated. A byte per texel (a 1k image 1 MB), and a third
    // more for its mip levels.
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

        // How much of a square around the texture coordinates the surface covers, 0 to 1: for a ray whose width there
        // is that of many texels. width: the square's in texture coordinates (of an image that isn't square the
        // geometric mean over both). For one of at most a texel its share on the surface's side of the edge through the
        // texels around it, taken as straight. 1 where the coordinates are no numbers
        [[nodiscard]] Float coverage(const Float4& texCoords, Float width) const noexcept;

        // How much of a rectangle of texture coordinates (its corners) the surface covers, by the mean of the texels
        // around it: 1 only where it covers all of it, 0 only where it covers none of it (within a byte's steps)
        [[nodiscard]] Float coverageWithin(const Float4& minimum, const Float4& maximum) const noexcept;

        // Whether any texel lies below the threshold: a mask that cuts nothing out needn't be asked
        [[nodiscard]] bool cutsAnything() const noexcept;

    private:
        // The image, and its mip levels, each of whose texels is the share of what it covers that lies at the threshold
        // or above (0 to 255)
        std::vector<TexelLevel> levels;
        // the image's width in texels, the geometric mean with its height
        Float texelsAcross;
        // the threshold in the opacities' units
        Float limit;
        // the image's texels, the levels' after them
        ASizeT imageSize;
        std::vector<UInt_8> opacities;

        // The four texels of a level that a point lies between
        [[nodiscard]] Float4 texelsOf(const TexelLevel& level, const Int4& indices) const noexcept;

        // The coverage of a level's texel at the point, between those around it
        [[nodiscard]] Float levelCoverage(const TexelLevel& level, const Float4& texCoords) const noexcept;
    };
}
