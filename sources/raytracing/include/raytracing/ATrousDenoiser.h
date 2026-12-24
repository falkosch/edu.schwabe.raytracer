#pragma once

#include "common/HDRImage.h"
#include "common/SpectralImage.h"

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Denoises a rendered image (sRGB-linear): the edge-avoiding a-trous wavelet filter (Dammertz et al. 2010), 5
    // passes of a 5 x 5 B3-spline kernel spread by 1, 2, 4, 8 and 16 pixels, with the edge-stopping weights of SVGF
    // (Schied et al. 2017). The guides of each pixel (PixelFeatures, averaged over its sub-samples): the normal
    // (x, y, z) and depth (w, 0 where the pixel sees no surface) in guides, the diffuse albedo (x, y, z) in albedos.
    // A neighbour weighs less the more its normal, depth or albedo differ, and the more its luminance differs against
    // the noise's spread there, filtered along with the colour, and not at all where the surface doesn't lead to it
    // (reaches). Pixels that see no surface stay as they are. A pixel whose colour or spectrum is no number (a sample's
    // NaN or infinity) counts as black and is logged: compared as it is, it made the weights of all the pixels whose
    // taps reach it no numbers either, pass by pass, a block of 125 x 125.
    class ATrousDenoiser
    {
    public:
        // The buffers a denoising works in: the depth gradients and reaches, the layers in and out, the luminances
        // and the smoothed variance. A denoiser given the workspace of the ones before it takes their memory again
        // where the image's size is the same: allocated, zeroed and released per frame on one thread, they were a
        // fifth of a preview's denoising (.backlog/DONE/rendering-frame-output-costs.md). One denoiser at a time
        struct Workspace;

        [[nodiscard]] static std::shared_ptr<Workspace> createWorkspace();

        // workspace: the buffers to work in, or null for its own
        ATrousDenoiser(
            const HDRImage& guides, const HDRImage& albedos, std::shared_ptr<Workspace> workspace = nullptr
        );

        // Replaces the colour (x, y, z) of the image's pixels by the filtered one; w stays. The noise's spread is the
        // variance of each pixel's mean from its sub-samples where moments has them (the count, sum and sum of
        // squares of their compressed luminance in x, y and z; at least 2), and otherwise the variance of the
        // luminance around the pixel, among the pixels of the same surface (a single sub-sample), where a single
        // pixel far brighter than the pixels around it is limited first and its light above that spread over its
        // surface (estimateVariance, filterPass). contexts: the pixel
        // contexts that dither a sub-sample's hero wavelengths over the pixels (pixelContext) where their tents hold a
        // lamp's lines, whose dither the first pass takes out of the luminance it compares (contextGuide); 1 without.
        // spectra: the image's spectral bins, if any, filtered by the colours' weights (a limited pixel's scaled and
        // spread as its colour), so that they stay the image's spectra
        void denoise(
            HDRImage& image, const HDRImage* moments = nullptr, ASizeT contexts = One<ASizeT>(),
            SpectralImage* spectra = nullptr
        ) const;

        // The luminance the weights compare: compressed like a filmic view transform's shoulder (y / (1 + y)), so
        // that bright pixels don't dominate the differences
        [[nodiscard]] static Float compressedLuminance(const Float4& rgb) noexcept;

        // A pixel's guides from the sums over its sub-samples' hits: guide holds the normals' sum (x, y, z) and the
        // depths' sum (w), albedo the albedos' sum and the number of hits (w). They become the unit mean normal with
        // the mean depth, and the mean albedo (w = 0). A pixel without hits keeps depth 0 (it sees no surface: the
        // filter leaves it alone), and so does one whose normals cancel: sub-samples that see opposite surfaces (in
        // a mirror, the walls before and behind it) have no mean normal, and normalizing their sum would give NaN,
        // which the filter's passes spread over the pixels around.
        static void meanGuides(Float4& guide, Float4& albedo) noexcept;

    private:
        using Pixels = std::vector<Float4, AlignedAllocator<Float4>>;

        const Float4* normalDepth;
        const Float4* albedo;
        int width;
        int height;

        // its buffers: the three below and what denoise works in
        std::shared_ptr<Workspace> workspace;

        // The depth gradient: the smaller one-sided depth difference to a neighbour in the same row (x) and column
        // (y) that sees a surface, for the depth difference expected along an offset
        std::vector<Float>& gradientX;
        std::vector<Float>& gradientY;

        // How many pixels each pixel's surface leads on without a jump in depth (up to MaxReach), towards the pixels
        // before it in its row (x) and after it (y), and before it in its column (z) and after it (w). A tap counts
        // only where one of the two ways along a row and a column between it and the pixel stays on the surface: the
        // passes' taps lie up to 32 pixels apart, and without this, they reached over what lies in front of the
        // surface (the Lamps scene's niches have one back wall behind the cabinet's partitions: each niche took the
        // light of the niches beside it where it was about as bright, the laser's x +0.007 and y -0.010, and the
        // strips beside the partitions kept specks of the other niche's colour)
        Pixels& reaches;

        [[nodiscard]] ASizeT indexOf(int px, int py) const noexcept;
        [[nodiscard]] bool inside(int px, int py) const noexcept;
        [[nodiscard]] bool seesSurface(ASizeT index) const noexcept;
        [[nodiscard]] Float oneSidedDifference(int px, int py, int dx, int dy) const noexcept;

        // The reaches of 8 lines at once (lanes): from their first pixels (starts) the step on, over length pixels,
        // into the component of reaches, with the depth gradient along the step; lanes: how many lines there are
        void scanReaches(
            const Int8& starts, Int8::ValueType step, int length, const std::vector<Float>& gradient, ASizeT component,
            ASizeT lanes
        ) noexcept;

        // A window's taps around any pixel, and the taps of one pixel's window with their weights, in blocks of 8
        // lanes
        struct Window;
        struct Taps;

        // The image's layers as the passes filter them
        struct Layers;

        // The pixels' smoothed variance as the luminance weights take it
        struct Smoothing;

        // The variance (w of colors) smoothed by the 3 x 3 Gaussian among the pixels that see a surface, as the
        // scale of the luminance differences (smoothing.scales), for every pixel at once before a pass
        void smoothVariance(const Pixels& colors, Smoothing& smoothing) const noexcept;

        // The taps of the pixel's window: those inside the image that see a surface its own leads to, each with its
        // kernel weight times the weights of its guides (max(0, cosine)^128 of the normals, the exponential of the
        // depth difference per the expected one and of the albedo difference per AlbedoSigma) and of its luminance
        // difference to the pixel per luminanceScale (luminance: the pixels' compressed luminance, or null without
        // that weight), 8 taps at a time
        void gatherTaps(
            Taps& taps, const Window& window, int px, int py, const Float* luminance, Float luminanceScale
        ) const noexcept;

        // The variance of the compressed luminance around each pixel (w of colors), among its neighbours (7 x 7) of
        // the same surface by the guides' weights. Before that, a pixel that is brighter than its neighbours' mean by
        // more than OutlierSpreads times their spread is scaled down to that mean (colors and luminance): one
        // sample's rare bright path, which the luminance weights would keep as a speck (they take it for an edge).
        // The spectra (empty without) are scaled alike. What the scaling takes off stays in the layers' excess, which
        // the passes filter by the image's weights (filterPass) and denoise adds to the image again: the light
        // stays, spread over its surface as the image's noise is. Dropped, a preview lost the light of whatever
        // few of its pixels find: a slit seen through a rough prism 85 % (its few rays find it in one pixel of 30),
        // and behind a dispersing prism the green pixels, the brightest, the most: a purple band. Spread before the
        // passes instead (over the 7 x 7 neighbours), it stood as squares, which the luminance weights kept.
        void estimateVariance(std::vector<Float>& luminance, Layers& layers) const;

        // The variance of each pixel's mean (w of colors) from the moments of its sub-samples
        static void varianceOfMeans(const HDRImage& moments, Pixels& colors) noexcept;

        // The luminance the first pass compares where the pixel contexts dither a lamp's lines (guide): each pixel's
        // less the amount by which the pixels of its context around it (7 x 7, of its surface by the guides' weights,
        // without the pixel itself) exceed all of them there. The contexts whose tents hold a line are brighter than
        // the others on every surface it lights; compared as they are, the luminance weights keep them apart, and
        // as they are the fewer, each of their pixels takes more of the others' light than they take of its own
        // (the Lamps scene's laser and sodium niches lost 6 and 7 % of their light in previews). A feature of the
        // image stays: around a line one pixel wide, its pixels' context is as bright as all.
        void contextGuide(const std::vector<Float>& luminance, ASizeT contexts, std::vector<Float>& guide) const;

        // One pass of the filter at the step (the kernel's spread): colours (x, y, z) and their variance (w), and with
        // the colours' weights the spectra (none where empty), and the light above the limits (excess, with its
        // spectra), at the pixels that have any of it among their taps: the weights compare the image's luminance,
        // which is without that light, so a bright pixel's light isn't kept where it is. (By weights without the
        // luminance's, a second exponential per 8 taps, 3 % more of a rough prism's light stayed, for twice the
        // denoiser's added time: 15 to 26 % instead of 8 to 15.)
        void filterPass(
            int step, const Layers& layersIn, const std::vector<Float>& luminance, const Smoothing& smoothing,
            Layers& layersOut
        ) const noexcept;
    };
}
