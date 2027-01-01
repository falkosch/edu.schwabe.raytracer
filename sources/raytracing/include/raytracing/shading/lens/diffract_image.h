#pragma once

#include "DiffractionResult.h"

#include <shading/ApertureShape.h>
#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    class HDRImage;
    class SpectralImage;

    // The light that the edge of a lens's opening bends, as a filter over a finished image (scene-linear, before the
    // view transform): around what is far brighter than the rest of the image lies the opening's far field
    // (DiffractionKernel), the rays of its blades or the glow of a round one, larger the longer the wavelength.
    //
    // Only the light above a cap is spread, what a pixel has beyond 1/64 of the image's level per the share that
    // leaves a pixel at all (the level: the squared mean of the luminances' roots, which a few bright pixels hardly
    // move): below it the image stays as it is, since what its pixels would give each other doesn't show, and an image
    // without bright parts isn't touched. The filter reaches as far as the light still shows (1/256 of the level), at
    // most over the image. The light it takes from a pixel it gives to others: but for what leaves the image, the sum
    // stays.
    //
    // spectra: the image's spectra, which are filtered bin by bin and get their part too; without them (null) the
    // image's X, Y and Z spread by their mean wavelengths for white light (a sensor's image then stays as it is).
    // pixelPhase: 2 pi times the opening's radius times a pixel's width per the sensor's distance, in nanometres: per
    // a wavelength the phase that DiffractionKernel takes
    DiffractionResult diffractImage(
        HDRImage& image, SpectralImage* spectra, const shading::ApertureShape& aperture, Float pixelPhase
    );
}
