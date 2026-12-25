#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The lookups that take the mean of an image with mip levels over a footprint, as graphics hardware filters
    // anisotropically: trilinear between the two levels whose texels are about as wide as the footprint's shorter axis,
    // at up to MaxAnisotropy places side by side along its longer one (a longer footprint takes wider texels). For
    // the images that keep their texels in different ways (HDRImage, NormalMap)
    struct [[nodiscard]] FootprintLookups
    {
        // The most lookups along the footprint's longer axis
        static constexpr auto MaxAnisotropy = static_cast<Float>(16);

        // Whether the footprint is longer than a texel of the image and the image has levels. Where it isn't, one
        // bilinear lookup in the image at the point takes the place of these, and nothing below is set
        bool minified;

        // How many lookups, the first one's texture coordinates and the step from one to the next
        ASizeT count;
        Float4 first;
        Float4 step;

        // The finer of the two levels (0 the image, k the k-th below it), and the share of the next coarser one: 0
        // where the finer one alone counts
        ASizeT finer;
        Float coarserShare;

        // footprint: an ellipse around the coordinates by how far two conjugate diameters of it reach, (u1, v1, u2,
        // v2); resolution: the image's width, height, width, height; levels: how many it has below itself
        FootprintLookups(
            const Float4& texCoords, const Float4& footprint, const Float4& resolution, ASizeT levels
        ) noexcept;
    };
}
