#pragma once

#include "common/HDRImage.h"
#include "common/SpectralImage.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The light that the fog scatters towards the primary rays of a denoised frame (PrimaryFog), per pixel, apart from
    // the surfaces' light: the denoiser's guides (ATrousDenoiser: normals, depths, albedos) know nothing of the air
    // before a surface, so that they would keep a beam's noise at every edge of the texture behind it and leave the
    // background's alone. The filter is an a-trous one of Passes passes (rows, then columns, of a B3 spline's 5 taps,
    // 1, 2, ... pixels apart), whose taps weigh less the more their depth differs. It filters the light and what it is
    // expected to be (FogScattering::expected: without noise, with every outline of the fogs and the beams), and each
    // pixel takes its own expected light times the filtered light per the filtered expected one: what is filtered is
    // about the shadows and the lights' details, the outlines stay sharp, and the noise goes at them too.
    //
    // Halloween in a mist with wisps, a preview, against 256 samples per ray unfiltered (the root mean square of the
    // compressed luminances' differences, of 255): 8 samples 4.5, by one pass 1.9, by two 1.6, by three 2.0 (they blur
    // the beams' edges); 4 samples by two passes 1.7. Weights by the brightness too kept the edges, but single bright
    // samples as specks: 1.6 to 1.9.
    class FogImage
    {
    public:
        static constexpr ASizeT Passes = 2;

        // The taps whose depth differs by more than this share of the pixel's weigh nothing
        static constexpr auto DepthTolerance = static_cast<Float>(0.2);

        // Those whose expected light differs from the pixel's by more than this share of both together weigh nothing (3
        // times as much, or a third): a shadow in a dense fog would darken the thin one around its outline
        static constexpr auto ContrastTolerance = static_cast<Float>(0.5);

        // For a frame of the resolution, with spectra or without: the memory of the frame before where it fits, its
        // values left as they were (clear)
        void prepare(const Size2& resolutionIn, bool spectral);

        [[nodiscard]] const Size2& getResolution() const noexcept;

        // The pixel without any sample
        void clear(ASizeT index) noexcept;

        // One more sample of the pixel: the light as linear sRGB and as its spectrum's bins, about how much it is, and
        // how far the fog goes
        void add(ASizeT index, const Float4& rgb, const Float8& bins, Float expected, Float depth) noexcept;

        // The mean of the pixel's samples so far, unfiltered: linear sRGB, 0 without any
        [[nodiscard]] Float4 meanOf(ASizeT index) const noexcept;

        // The pixels' means over their samples, filtered, on top of the image and its spectra (null without)
        void addFiltered(HDRImage& image, SpectralImage* spectra);

    private:
        using Lights = std::vector<Float8, AlignedAllocator<Float8>>;

        Size2 resolution{};
        // per pixel: linear sRGB, the number of samples, the depths' sum and how many it has, the expected light
        Lights lights;
        // per pixel: the light's spectrum in the spectral image's bins; empty without
        Lights spectra;
        std::vector<Float> depths;
        std::vector<Float> expectations;
        // the passes' output, swapped with the input
        Lights filteredLights;
        Lights filteredSpectra;

        // One pass along the rows (stride 1) or the columns (the width), the taps so many pixels apart
        void filter(int step, bool alongRows) noexcept;
    };
}
