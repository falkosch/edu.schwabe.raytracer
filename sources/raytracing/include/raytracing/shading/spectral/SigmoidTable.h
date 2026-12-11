#pragma once

#include <vectorization.h>

#include <array>
#include <vector>

namespace raytracer::spectral
{
    using namespace vectorization;

    // Jakob and Hanika's reflectance spectra for RGB colours ("A Low-Dimensional Function Space for Efficient Spectral
    // Upsampling", Eurographics 2019): a sigmoid of a quadratic polynomial of the wavelength,
    //   f(t) = S(c0 t^2 + c1 t + c2),  S(x) = 1/2 + x / (2 sqrt(1 + x^2)),
    // smooth, within [0, 1] at every wavelength, and of every colour of linear sRGB within [0, 1] under D65. t is the
    // wavelength over the visible range, 0 at LAMBDA_MIN and 1 at LAMBDA_MAX (the paper's 360 to 830 nm are the
    // renderer's 380 to 780 here: the colours are fitted to the renderer's own colour matching functions and D65).
    //
    // The coefficients of a colour come from three tables, one per channel that is the largest (Algorithm 2): its value
    // z on Resolution nodes smoothstep(smoothstep(k / (Resolution - 1))) (where the coefficients change fastest: near
    // black and near the brightest colours, Figure 5), the other two channels per it on Resolution even steps from 0 to
    // 1, trilinearly between the nodes. Each node's coefficients minimize the CIE76 colour difference between the
    // colour and the spectrum's under D65 (Levenberg-Marquardt, as the reference implementation rgb2spec_opt of
    // Mitsuba: analytic derivatives), starting at the node Resolution / 5 from 0 and along z from node to node, up and
    // then down, each from the three before it, extrapolated, until the difference is below 0.01 (the colours by
    // Simpson's rule at half the tables' 5 nm; the renderer's own sampling of a node's spectrum differs from it by
    // 0.025 on average, at most 0.25). Computed once, in parallel, in double precision: 0.07 s on 32 threads, 1 s on
    // one; the same on every compiler and for any number of threads. A colour's spectrum through the renderer's
    // sampling (4000 random colours, a third of them saturated): a CIE76 difference of 0.06 on average, 0.33 for 99 %
    // of them, at most 1.15 (a saturated red, between nodes; a resolution of 32: 0.15, 1.0 and 3.6).
    class SigmoidTable
    {
    public:
        static constexpr ASizeT Resolution = 64;

        // The tables, computed on the first call (in parallel: call it outside of parallel regions first)
        [[nodiscard]] static const SigmoidTable& tables();

        // The coefficients (c0, c1, c2, 0) of a colour of linear sRGB with its largest channel above 0 and every
        // channel within [0, 1] (w is ignored), trilinear between the nodes. Greys take the closed form instead
        // (rgbToReflectance): the tables give them within their interpolation's error only.
        [[nodiscard]] Float4 coefficients(const Float4& rgb) const noexcept;

        // The coefficients of a node: of the table of the largest channel (0 red, 1 green, 2 blue), its brightness
        // node and the steps of the channel after it (x) and the one after that (y), cyclically
        [[nodiscard]] Float4 node(ASizeT largest, ASizeT brightness, ASizeT y, ASizeT x) const noexcept;

        // The brightness of a node (smoothstep(smoothstep(k / (Resolution - 1))))
        [[nodiscard]] Float brightnessNode(ASizeT k) const noexcept;

        // The largest CIE76 difference between a node's colour and its spectrum's, over the nodes brighter than
        // MinCheckedBrightness (L* 0.09: the darker ones lie within their L* of black whatever their spectrum)
        [[nodiscard]] double largestDifference() const noexcept;

        static constexpr double MinCheckedBrightness = 1e-4;

    private:
        SigmoidTable();

        // the nodes' coefficients, (((largest * Resolution + z) * Resolution + y) * Resolution + x)
        std::vector<Float4, AlignedAllocator<Float4>> entries;
        // the brightness nodes in blocks of 8, and each block's last node
        std::array<Float8, Resolution / 8> brightnessBlocks;
        Float8 blockLasts;
        double worstDifference = 0;
    };

    // The spectrum of the coefficients at the normalized wavelengths t (0 at LAMBDA_MIN, 1 at LAMBDA_MAX), to the
    // precision of its value also where it is dark
    Float8 sigmoidSpectrum(const Float4& coefficients, const Float8& normalized) noexcept;
}
