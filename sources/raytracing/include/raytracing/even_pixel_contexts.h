#pragma once

#include "common/HDRImage.h"

namespace raytracer
{
    using namespace vectorization;

    // What a tile shows before the denoiser is through, where its pixels take the contexts of a sub-sample in turn
    // (pixelContext; contexts: how many): the image without their pattern, into shown. The wavelengths of a context
    // see more or less of a saturated light than all of them together, a lamp's line some contexts not at all: a
    // checker of light and dark pixels, which the denoiser averages. Each pixel is scaled, at most by 2, and shifted
    // so that the pixels of its context around it (a block of 8 x 8, those of its surface by the guides) have the
    // mean of all of them there: the pattern goes, the noise and the mean stay. guides, albedos: the denoiser's,
    // summed over the sub-samples (ATrousDenoiser::meanGuides)
    void evenPixelContexts(
        const HDRImage& image, const HDRImage& guides, const HDRImage& albedos, const Size2& tileStart,
        const Size2& tileExtent, ASizeT contexts, HDRImage& shown
    ) noexcept;
}
