#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class HDRImage;

    // The denoiser's guides of a preview through a lens, where the lens blurs: a pixel out of focus has the guides of
    // the few surfaces its primary rays met, a mix that differs from pixel to pixel as the image's noise does, so the
    // denoiser took every pixel for a surface of its own and left the blur's noise. With many primary rays a pixel's
    // guides would be the mean of what the blur's disc shows; here that mean comes from the pixels around: each
    // pixel whose blur is at least MinBlur pixels wide takes the sums of the pixels within half its blur's radius (at
    // most MaxRadius pixels) that are at least half as blurred as itself (what is in focus beside a blurred
    // background is no part of it). The guides then change as smoothly as the blurred image does.
    //
    // guides, albedos: the sums over each pixel's rays (ATrousDenoiser::meanGuides takes them after this). blurs: per
    // pixel the widest blur that its rays saw, in pixels
    void smoothBlurredGuides(HDRImage& guides, HDRImage& albedos, const std::vector<Float>& blurs);
}
