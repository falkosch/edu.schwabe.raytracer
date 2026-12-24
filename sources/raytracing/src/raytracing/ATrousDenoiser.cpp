#include "raytracing/ATrousDenoiser.h"
#include "../stdafx.h"
#include "raytracing/common/float_array.h"
#include "raytracing/pixel_context.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <limits>
#include <logging.h>
#include <memory>
#include <optional>
#include <string>
#include <utility>

static const auto Log = logging::scope("Denoiser");

namespace raytracer
{
    namespace
    {
        // SVGF's edge-stopping parameters: the power of the normals' cosine (2^7 = 128), the depth difference per the
        // expected one, the luminance difference per the noise's standard deviation; the albedo difference per this
        constexpr int NormalPowerSquarings = 7;
        const auto DepthSigma = One<Float>();
        constexpr auto LuminanceSigma = static_cast<Float>(4);
        constexpr auto AlbedoSigma = static_cast<Float>(0.1);

        // the passes, and the radius of the window of the variance estimate (7 x 7)
        constexpr int Passes = 5;
        constexpr int VarianceRadius = 3;

        // the B3-spline kernel of the a-trous wavelet transform, and the 3 x 3 Gaussian that smooths the variance
        constexpr auto Kernel = floatArray({1.0 / 16.0, 1.0 / 4.0, 3.0 / 8.0, 1.0 / 4.0, 1.0 / 16.0});
        constexpr auto Gaussian = floatArray({1.0 / 4.0, 1.0 / 2.0, 1.0 / 4.0});

        // the least expected depth difference, relative to the depth
        constexpr auto DepthTolerance = static_cast<Float>(1e-3);

        // Two pixels next to each other lie on one surface (ATrousDenoiser::reaches) where their depths differ by at
        // most this many of the smaller of their depth gradients along the step between them, plus DepthTolerance (a
        // pixel between two jumps has a large one, its neighbours beyond them don't): on a wall facing the camera, a
        // jump of about 2 % of its depth. The Lamps scene's partitions stand 7 % in front of its back wall: they
        // separate the niches up to 256, at 1024 mercury's and neon's niches took their neighbours' light again. With
        // 4, the Cornell box's noise between two seeds was 10 % higher (2.48 % of its mean luminance against 2.74),
        // the Showcase's too (11.1 % against 12.2): inside glass and mirrors, whose guides are the surfaces seen
        // through them, the depths jump between their parts; 64 left +1.6 and +3.4 %
        constexpr auto ConnectionSpreads = static_cast<Float>(64);

        // the farthest tap of the last pass: 2 taps of 2^(Passes - 1) pixels
        constexpr int MaxReach = 2 << (Passes - 1);

        // A pixel of a single sub-sample is limited where it is brighter than its neighbours' mean compressed
        // luminance plus this many of their standard deviations and OutlierTolerance, and the neighbours of its
        // surface weigh at least OutlierNeighbours pixels. 2.5 spreads: 3 leave specks on a noisy surface (the far
        // side's light of a subsurface material), 2 take a third of a line one pixel wide.
        constexpr auto OutlierSpreads = static_cast<Float>(2.5);
        constexpr auto OutlierTolerance = static_cast<Float>(0.02);
        constexpr auto OutlierNeighbours = static_cast<Float>(8);

        // the guides' weight from which a pixel next to another lies on its surface (a slope's depth term alone
        // leaves 0.37)
        constexpr auto SameSurfaceWeight = static_cast<Float>(0.1);

        // keeps the luminance weight finite where the variance is 0
        constexpr auto LuminanceEpsilon = static_cast<Float>(1e-4);

        // Whether the pixels next to each other in the lanes lie on one surface: by their depths (0: no surface) and
        // their depth gradients along the step between them
        [[nodiscard]] Float8::VectorBoolType connected(
            const Float8& depth, const Float8& nextDepth, const Float8& gradient, const Float8& nextGradient
        ) noexcept
        {
            const auto expected = Float8(ConnectionSpreads) * min(gradient, nextGradient)
                                  + Float8(DepthTolerance) * max(depth, nextDepth);
            return (depth > Zero<Float8>()) & (nextDepth > Zero<Float8>())
                   & (vectorization::abs(nextDepth - depth) <= expected);
        }

        template <typename Values>
        void computeLuminance(const Values& colors, std::vector<Float>& luminance) noexcept
        {
#pragma omp parallel for
            for (int i = 0; i < static_cast<int>(colors.size()); ++i)
            {
                luminance[static_cast<ASizeT>(i)] =
                    ATrousDenoiser::compressedLuminance(colors[static_cast<ASizeT>(i)]);
            }
        }

        // Whether every lane is a number: one less itself is 0, infinity and NaN less themselves are NaN
        template <typename Vector>
        [[nodiscard]] bool isFinite(const Vector& values) noexcept
        {
            return allTrue(values - values == Zero<Vector>());
        }

        // Sets the pixels whose colour (x, y, z) or spectrum (none where empty) is no number to black, w stays; how
        // many there were
        template <typename Colors, typename Spectra>
        [[nodiscard]] ASizeT blackenUnusablePixels(Colors& colors, Spectra& spectra) noexcept
        {
            const auto count = static_cast<int>(colors.size());
            const auto withSpectra = !spectra.empty();
            auto unusable = 0;
#pragma omp parallel for reduction(+ : unusable)
            for (int i = 0; i < count; ++i)
            {
                const auto index = static_cast<ASizeT>(i);
                if (isFinite(zeroW(colors[index])) && (!withSpectra || isFinite(spectra[index])))
                {
                    continue;
                }
                colors[index] = blend<false, false, false, true>(Zero<Float4>(), colors[index]);
                if (withSpectra)
                {
                    spectra[index] = Zero<Float8>();
                }
                ++unusable;
            }
            return static_cast<ASizeT>(unusable);
        }
    }

    // A square window's taps around a pixel, row by row in blocks of 8 lanes: their offsets in pixels and in the
    // image's pixel array, their kernel weights and which lanes are taps at all (the last block's other lanes aren't)
    struct ATrousDenoiser::Window
    {
        // the variance window's 49 taps, rounded up to whole lanes
        static constexpr ASizeT MaxBlocks = 7;

        Float8 dx[MaxBlocks];
        Float8 dy[MaxBlocks];
        Float8 kernels[MaxBlocks];
        Float8::VectorBoolType taps[MaxBlocks];
        Int8 offsets[MaxBlocks];
        // the components of a tap's reaches back towards the pixel: before it in its row where it lies after the
        // pixel (0), else after it (1), and so in its column (2, 3)
        Int8 backX[MaxBlocks];
        Int8 backY[MaxBlocks];
        ASizeT blocks = Zero<ASizeT>();

        // The window of the radius (in taps), its taps the step apart, in an image of the width; kernel: the weights
        // along one axis (a tap's is the product of its two), or null for taps that weigh 1
        Window(const int radius, const int step, const int width, const Float* const kernel) noexcept
        {
            const auto side = 2 * radius + 1;
            const auto count = static_cast<ASizeT>(side * side);
            blocks = (count + Float8::SIZE - One<ASizeT>()) / Float8::SIZE;
            assert(blocks <= MaxBlocks);
            for (auto tap = Zero<ASizeT>(); tap < blocks * Float8::SIZE; ++tap)
            {
                const auto block = tap / Float8::SIZE;
                const auto lane = tap % Float8::SIZE;
                const auto used = tap < count;
                const auto kx = static_cast<int>(tap) % side;
                const auto ky = static_cast<int>(tap) / side;
                const auto tapX = used ? (kx - radius) * step : 0;
                const auto tapY = used ? (ky - radius) * step : 0;
                dx[block][lane] = static_cast<Float>(tapX);
                dy[block][lane] = static_cast<Float>(tapY);
                kernels[block][lane] = !used ? Zero<Float>() : kernel ? kernel[kx] * kernel[ky] : One<Float>();
                offsets[block][lane] = static_cast<Int8::ValueType>(tapY * width + tapX);
                backX[block][lane] = tapX < 0 ? 1 : 0;
                backY[block][lane] = tapY < 0 ? 3 : 2;
            }
            for (auto block = Zero<ASizeT>(); block < blocks; ++block)
            {
                const auto first = static_cast<Float>(block * Float8::SIZE);
                taps[block] = laneIndices() + Float8(first) < Float8(static_cast<Float>(count));
            }
        }

    private:
        [[nodiscard]] static Float8 laneIndices() noexcept
        {
            return Float8(0, 1, 2, 3, 4, 5, 6, 7);
        }
    };

    // A pixel's taps in its window's blocks: the pixels' indices (the pixel's own in lanes that are no tap), which
    // lanes are taps inside the image that see a surface, as bits, and their weights (0 in the other lanes)
    struct ATrousDenoiser::Taps
    {
        Int8 indices[Window::MaxBlocks];
        Float8 weights[Window::MaxBlocks];
        UInt_32 valid[Window::MaxBlocks];
    };

    // What a pass filters: the colours (x, y, z) with their variance (w) and the spectra (none where empty), and
    // the light above the pixels' limits (estimateVariance; none where excess is empty) with its spectra and where
    // there is any (present: 1 or 0 per pixel, to gather)
    struct ATrousDenoiser::Layers
    {
        Pixels colors;
        SpectralImage::Pixels spectra;
        Pixels excess;
        SpectralImage::Pixels spectralExcess;
        std::vector<Float> present;
    };

    // What the passes' luminance weights compare against, per pixel in blocks of 8 along the rows (a row's last
    // block may reach beyond it): the variance smoothed by the 3 x 3 Gaussian among the pixels that see a surface,
    // as LuminanceSigma times its root plus LuminanceEpsilon (scales), from the sums along the rows of the variances
    // and of the weights (rowVariances, rowWeights: a row of zeros before the first and after the last)
    struct ATrousDenoiser::Smoothing
    {
        using Blocks = std::vector<Float8, AlignedAllocator<Float8>>;

        ASizeT blocksPerRow;
        Blocks rowVariances;
        Blocks rowWeights;
        Blocks scales;

        Smoothing(const int width, const int height)
            : blocksPerRow((static_cast<ASizeT>(width) + Float8::SIZE - One<ASizeT>()) / Float8::SIZE),
              rowVariances(blocksPerRow * (static_cast<ASizeT>(height) + Two<ASizeT>()), Zero<Float8>()),
              rowWeights(rowVariances.size(), Zero<Float8>()), scales(blocksPerRow * static_cast<ASizeT>(height))
        {
        }

        [[nodiscard]] Float scaleAt(const int px, const int py) const noexcept
        {
            const auto column = static_cast<ASizeT>(px);
            return scales[static_cast<ASizeT>(py) * blocksPerRow + column / Float8::SIZE][column % Float8::SIZE];
        }

        // whether it is one for an image of that size
        [[nodiscard]] bool fits(const int width, const int height) const noexcept
        {
            const auto blocks = (static_cast<ASizeT>(width) + Float8::SIZE - One<ASizeT>()) / Float8::SIZE;
            return blocks == blocksPerRow && scales.size() == blocksPerRow * static_cast<ASizeT>(height);
        }
    };

    struct ATrousDenoiser::Workspace
    {
        std::vector<Float> gradientX;
        std::vector<Float> gradientY;
        Pixels reaches;
        Layers layers;
        Layers filtered;
        std::vector<Float> luminance;
        // the luminance the limited pixels keep (estimateVariance), the pixels' contexts (contextGuide) and the
        // luminance the first pass compares
        std::vector<Float> limited;
        std::vector<Float> pixelContexts;
        std::vector<Float> guide;
        std::optional<Smoothing> smoothing;
    };

    std::shared_ptr<ATrousDenoiser::Workspace> ATrousDenoiser::createWorkspace()
    {
        return std::make_shared<Workspace>();
    }

    ATrousDenoiser::ATrousDenoiser(
        const HDRImage& guides, const HDRImage& albedos, std::shared_ptr<Workspace> workspaceIn
    )
        : normalDepth(guides.getData()), albedo(albedos.getData()),
          width(static_cast<int>(x(guides.getResolution()))), height(static_cast<int>(y(guides.getResolution()))),
          workspace(workspaceIn ? std::move(workspaceIn) : createWorkspace()), gradientX(workspace->gradientX),
          gradientY(workspace->gradientY), reaches(workspace->reaches)
    {
        assert(x(albedos.getResolution()) == x(guides.getResolution()));
        assert(y(albedos.getResolution()) == y(guides.getResolution()));
        // of the frame before where the size is the same: every value is written below
        const auto pixels = static_cast<ASizeT>(width) * static_cast<ASizeT>(height);
        gradientX.resize(pixels);
        gradientY.resize(pixels);
        reaches.resize(pixels);
#pragma omp parallel for
        for (int py = 0; py < height; ++py)
        {
            for (int px = 0; px < width; ++px)
            {
                const auto index = indexOf(px, py);
                reaches[index] = Zero<Float4>();
                gradientX[index] = oneSidedDifference(px, py, 1, 0);
                gradientY[index] = oneSidedDifference(px, py, 0, 1);
            }
        }

        // the reaches along 8 rows at a time, then along 8 columns (the last line again in lanes beyond the image)
        constexpr auto Lanes = static_cast<int>(Float8::SIZE);
        const auto lanes = Int8(0, 1, 2, 3, 4, 5, 6, 7);
#pragma omp parallel for
        for (int first = 0; first < height; first += Lanes)
        {
            const auto count = static_cast<ASizeT>(std::min(Lanes, height - first));
            const auto rows = min(lanes + Int8(first), Int8(height - 1)) * Int8(width);
            scanReaches(rows, 1, width, gradientX, 0, count);
            scanReaches(rows + Int8(width - 1), -1, width, gradientX, 1, count);
        }
#pragma omp parallel for
        for (int first = 0; first < width; first += Lanes)
        {
            const auto count = static_cast<ASizeT>(std::min(Lanes, width - first));
            const auto columns = min(lanes + Int8(first), Int8(width - 1));
            scanReaches(columns, width, height, gradientY, 2, count);
            scanReaches(columns + Int8((height - 1) * width), -width, height, gradientY, 3, count);
        }
    }

    void ATrousDenoiser::scanReaches(
        const Int8& starts, const Int8::ValueType step, const int length, const std::vector<Float>& gradient,
        const ASizeT component, const ASizeT lanes
    ) noexcept
    {
        constexpr auto Components = static_cast<Int8::ValueType>(2);
        const auto* const depths = reinterpret_cast<const Float*>(normalDepth) + 3;
        auto* const values = reinterpret_cast<Float*>(reaches.data()) + component;
        const auto limit = Float8(static_cast<Float>(MaxReach));
        auto pixels = starts;
        auto depth = gather(depths, pixels << Components);
        auto slope = gather(gradient.data(), pixels);
        // the first pixel of each line reaches nothing before it
        auto reach = Zero<Float8>();
        for (auto i = 1; i < length; ++i)
        {
            const auto next = pixels + Int8(step);
            const auto nextDepth = gather(depths, next << Components);
            const auto nextSlope = gather(gradient.data(), next);
            reach = select(
                connected(depth, nextDepth, slope, nextSlope), min(reach + One<Float8>(), limit), Zero<Float8>()
            );
            for (auto lane = Zero<ASizeT>(); lane < lanes; ++lane)
            {
                values[static_cast<ASizeT>(next[lane]) * Float4::SIZE] = reach[lane];
            }
            pixels = next;
            depth = nextDepth;
            slope = nextSlope;
        }
    }

    Float ATrousDenoiser::compressedLuminance(const Float4& rgb) noexcept
    {
        const Float4 weights(
            static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722), Zero<Float>()
        );
        const auto luminance = max(Zero<Float>(), dot3(rgb, weights));
        return luminance / (One<Float>() + luminance);
    }

    void ATrousDenoiser::meanGuides(Float4& guide, Float4& albedo) noexcept
    {
        const auto hits = wwww(albedo);
        if (!(x(hits) > Zero<Float>()))
        {
            return;
        }
        const auto normalSum = zeroW(guide);
        const auto lengthSquared = dot3v(normalSum, normalSum);
        if (!(x(lengthSquared) > Zero<Float>()))
        {
            guide = Zero<Float4>();
            albedo = Zero<Float4>();
            return;
        }
        guide = blend<false, false, false, true>(normalSum / vectorization::sqrt(lengthSquared), guide / hits);
        albedo = zeroW(albedo / hits);
    }

    void ATrousDenoiser::denoise(
        HDRImage& image, const HDRImage* const moments, const ASizeT contexts, SpectralImage* const spectra
    ) const
    {
        const auto count = static_cast<ASizeT>(width) * static_cast<ASizeT>(height);
        assert(x(image.getResolution()) * y(image.getResolution()) == count);
        assert(!moments || x(moments->getResolution()) * y(moments->getResolution()) == count);
        assert(!spectra || spectra->pixels().size() == count);
        // the workspace's buffers, of the frame before where the size is the same: what isn't written by every
        // frame is emptied here
        auto& layers = workspace->layers;
        layers.colors.assign(image.getData(), image.getData() + count);
        layers.spectra.clear();
        layers.excess.clear();
        layers.spectralExcess.clear();
        layers.present.clear();
        if (spectra)
        {
            // taken, not copied (8 MB of a 512 x 512 preview): the filtered spectra take their place below
            layers.spectra = std::move(spectra->pixels());
        }
        // A pixel that is no number (a sample's NaN or infinity) makes every weight that compares another pixel
        // with it none either: each pass spread it to all the pixels whose taps reach it, one pixel to a block of
        // 125 x 125 of the image and its spectra. It counts as black, and the log tells of it
        if (const auto unusable = blackenUnusablePixels(layers.colors, layers.spectra); unusable > Zero<ASizeT>())
        {
            Log.warn([unusable]
            {
                return std::to_string(unusable) + " pixels are no numbers (NaN or infinite): black for the denoiser";
            });
        }
        auto& luminance = workspace->luminance;
        luminance.resize(count);

        computeLuminance(layers.colors, luminance);
        if (moments)
        {
            varianceOfMeans(*moments, layers.colors);
        }
        else
        {
            estimateVariance(luminance, layers);
        }
        // the passes write every pixel of the layers they filter
        auto& filtered = workspace->filtered;
        filtered.colors.resize(count);
        filtered.spectra.resize(layers.spectra.size());
        filtered.excess.resize(layers.excess.size());
        filtered.spectralExcess.resize(layers.spectralExcess.size());
        filtered.present.resize(layers.present.size());
        // the first pass compares the luminance without the pixel contexts' dither, the later ones what it left
        auto& guide = workspace->guide;
        guide.clear();
        if (contexts > One<ASizeT>())
        {
            guide.resize(count);
            contextGuide(luminance, contexts, guide);
        }
        if (!workspace->smoothing || !workspace->smoothing->fits(width, height))
        {
            workspace->smoothing.emplace(width, height);
        }
        auto& smoothing = *workspace->smoothing;
        for (auto pass = 0; pass < Passes; ++pass)
        {
            smoothVariance(layers.colors, smoothing);
            filterPass(1 << pass, layers, pass == 0 && !guide.empty() ? guide : luminance, smoothing, filtered);
            std::swap(layers, filtered);
            computeLuminance(layers.colors, luminance);
        }

        // the light above the limits, spread over its surfaces, goes back onto the image
        const auto spreadsExcess = !layers.excess.empty();
#pragma omp parallel for
        for (int i = 0; i < static_cast<int>(count); ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            const auto color = spreadsExcess ? layers.colors[index] + layers.excess[index] : layers.colors[index];
            image[index] = blend<false, false, false, true>(color, image[index]);
        }
        if (spectra)
        {
            if (!layers.spectralExcess.empty())
            {
#pragma omp parallel for
                for (int i = 0; i < static_cast<int>(count); ++i)
                {
                    const auto index = static_cast<ASizeT>(i);
                    layers.spectra[index] += layers.spectralExcess[index];
                }
            }
            spectra->pixels() = std::move(layers.spectra);
        }
    }

    ASizeT ATrousDenoiser::indexOf(const int px, const int py) const noexcept
    {
        return static_cast<ASizeT>(py) * static_cast<ASizeT>(width) + static_cast<ASizeT>(px);
    }

    bool ATrousDenoiser::inside(const int px, const int py) const noexcept
    {
        return px >= 0 && py >= 0 && px < width && py < height;
    }

    bool ATrousDenoiser::seesSurface(const ASizeT index) const noexcept
    {
        return w(normalDepth[index]) > Zero<Float>();
    }

    Float ATrousDenoiser::oneSidedDifference(const int px, const int py, const int dx, const int dy) const noexcept
    {
        const auto index = indexOf(px, py);
        if (!seesSurface(index))
        {
            return Zero<Float>();
        }
        auto difference = std::numeric_limits<Float>::max();
        for (const auto side : {-1, 1})
        {
            const auto qx = px + side * dx;
            const auto qy = py + side * dy;
            if (inside(qx, qy) && seesSurface(indexOf(qx, qy)))
            {
                const auto neighbourDifference = w(normalDepth[indexOf(qx, qy)]) - w(normalDepth[index]);
                difference = min(difference, vectorization::abs(neighbourDifference));
            }
        }
        return difference < std::numeric_limits<Float>::max() ? difference : Zero<Float>();
    }

    // The guides of 8 taps at once: their pixels' components gathered into lanes. The terms keep the order of their
    // scalar form (the normals' dot product as dot3 sums it, the expected depth difference without an FMA), so the
    // weights are the ones of taps taken one by one.
    void ATrousDenoiser::gatherTaps(
        Taps& taps, const Window& window, const int px, const int py, const Float* const luminance,
        const Float luminanceScale
    ) const noexcept
    {
        const auto p = indexOf(px, py);
        const auto* const guides = reinterpret_cast<const Float*>(normalDepth);
        const auto* const albedos = reinterpret_cast<const Float*>(albedo);
        constexpr auto Components = static_cast<Int8::ValueType>(2);
        const auto& guide = normalDepth[p];
        const auto normalX = Float8(x(guide));
        const auto normalY = Float8(y(guide));
        const auto normalZ = Float8(z(guide));
        const auto depth = Float8(w(guide));
        const auto red = Float8(x(albedo[p]));
        const auto green = Float8(y(albedo[p]));
        const auto blue = Float8(z(albedo[p]));
        const auto gradientAlongX = Float8(gradientX[p]);
        const auto gradientAlongY = Float8(gradientY[p]);
        const auto depthTolerance = Float8(DepthTolerance * w(guide));
        const auto left = Float8(static_cast<Float>(-px));
        const auto right = Float8(static_cast<Float>(width - px));
        const auto top = Float8(static_cast<Float>(-py));
        const auto bottom = Float8(static_cast<Float>(height - py));
        const auto own = Int8(static_cast<Int8::ValueType>(p));
        const auto ownLuminance = luminance ? Float8(luminance[p]) : Zero<Float8>();
        const auto perLuminanceScale = Float8(luminanceScale);
        const auto perAlbedoSigma = Float8(One<Float>() / AlbedoSigma);
        const auto* const reachValues = reinterpret_cast<const Float*>(reaches.data());
        const auto& reach = reaches[p];
        const auto beforeX = Float8(x(reach));
        const auto afterX = Float8(y(reach));
        const auto beforeY = Float8(z(reach));
        const auto afterY = Float8(w(reach));
        for (auto block = Zero<ASizeT>(); block < window.blocks; ++block)
        {
            const auto& dx = window.dx[block];
            const auto& dy = window.dy[block];
            const auto inside = window.taps[block] & (dx >= left) & (dx < right) & (dy >= top) & (dy < bottom);
            // the pixel itself where the tap lies outside: any pixel that can be read
            const auto pixels = own + (window.offsets[block] & inside);
            const auto components = pixels << Components;
            const auto depths = gather(guides + 3, components);
            const auto distanceX = vectorization::abs(dx);
            const auto distanceY = vectorization::abs(dy);
            // the way first along the pixel's row, then along the tap's column, or first along the pixel's column,
            // then along the tap's row: the pixel's reach towards the tap and the tap's back towards the pixel
            const auto ownAlongX = select(dx > Zero<Float8>(), afterX, beforeX);
            const auto ownAlongY = select(dy > Zero<Float8>(), afterY, beforeY);
            const auto tapAlongX = gather(reachValues, components + window.backX[block]);
            const auto tapAlongY = gather(reachValues, components + window.backY[block]);
            const auto reached = ((ownAlongX >= distanceX) & (tapAlongY >= distanceY))
                                 | ((ownAlongY >= distanceY) & (tapAlongX >= distanceX));
            const auto valid = inside & (depths > Zero<Float8>()) & reached;
            taps.indices[block] = pixels;
            taps.valid[block] = static_cast<UInt_32>(isNegative(valid));
            if (taps.valid[block] == Zero<UInt_32>())
            {
                taps.weights[block] = Zero<Float8>();
                continue;
            }
            const auto cosines = (gather(guides, components) * normalX + gather(guides + 1, components) * normalY)
                + gather(guides + 2, components) * normalZ;
            auto normalFactor = max(Zero<Float8>(), cosines);
            for (auto squaring = 0; squaring < NormalPowerSquarings; ++squaring)
            {
                normalFactor *= normalFactor;
            }
            const auto expectedDepthDifferences = Float8(DepthSigma)
                * (gradientAlongX * distanceX + gradientAlongY * distanceY)
                + depthTolerance;
            const auto depthTerm = vectorization::abs(depths - depth) / expectedDepthDifferences;
            const auto albedoDifferences = max(
                max(vectorization::abs(gather(albedos, components) - red),
                    vectorization::abs(gather(albedos + 1, components) - green)),
                vectorization::abs(gather(albedos + 2, components) - blue)
            );
            const auto luminanceTerm =
                luminance ? vectorization::abs(gather(luminance, pixels) - ownLuminance) / perLuminanceScale
                          : Zero<Float8>();
            const auto exponent = multiplyAdd(albedoDifferences, perAlbedoSigma, depthTerm) + luminanceTerm;
            taps.weights[block] =
                select(valid, window.kernels[block] * normalFactor * exp(-exponent), Zero<Float8>());
        }
    }

    void ATrousDenoiser::estimateVariance(std::vector<Float>& luminance, Layers& layers) const
    {
        auto& colors = layers.colors;
        auto& spectra = layers.spectra;
        // the luminance the limited pixels keep: applied after all pixels have seen their neighbours as they came
        auto& limited = workspace->limited;
        limited.assign(luminance.size(), NegativeOne<Float>());
        const auto window = Window(VarianceRadius, 1, width, nullptr);
        // the taps next to the pixel (the 3 x 3 around it), as bits per block: by the window's own offsets (by the
        // offsets in the pixel array, a tap at the other end of the row before or after counted in images up to 4
        // pixels wide)
        UInt_32 beside[Window::MaxBlocks];
        for (auto block = Zero<ASizeT>(); block < window.blocks; ++block)
        {
            beside[block] = static_cast<UInt_32>(isNegative(
                (vectorization::abs(window.dx[block]) <= One<Float8>())
                & (vectorization::abs(window.dy[block]) <= One<Float8>())
            ));
        }
#pragma omp parallel for schedule(dynamic, 4)
        for (int py = 0; py < height; ++py)
        {
            Taps taps;
            for (int px = 0; px < width; ++px)
            {
                const auto p = indexOf(px, py);
                if (!seesSurface(p))
                {
                    continue;
                }
                gatherTaps(taps, window, px, py, nullptr, One<Float>());
                const auto own = Int8(static_cast<Int8::ValueType>(p));
                // weight, weight * l, weight * l^2 of the neighbours, in lanes
                auto weightLanes = Zero<Float8>();
                auto firstLanes = Zero<Float8>();
                auto secondLanes = Zero<Float8>();
                // the two brightest of the pixels next to it on its surface: a highlight's peak and a line one pixel
                // wide have two neighbours near them. (By the brightest alone, two bright pixels that happen to lie
                // next to each other stayed as they were: specks all over a slit's band behind rough glass.)
                auto brightestBeside = Zero<Float>();
                auto secondBeside = Zero<Float>();
                for (auto block = Zero<ASizeT>(); block < window.blocks; ++block)
                {
                    if (taps.valid[block] == Zero<UInt_32>())
                    {
                        continue;
                    }
                    // the pixel itself is the only tap with its index that weighs anything
                    const auto weights = select(taps.indices[block] == own, Zero<Float8>(), taps.weights[block]);
                    const auto values = gather(luminance.data(), taps.indices[block]);
                    const auto weighted = weights * values;
                    weightLanes += weights;
                    firstLanes += weighted;
                    secondLanes += weighted * values;
                    const auto brightTaps = static_cast<UInt_32>(isNegative(weights > Float8(SameSurfaceWeight)))
                                            & beside[block] & taps.valid[block];
                    for (auto lanes = brightTaps; lanes != Zero<UInt_32>(); lanes &= lanes - One<UInt_32>())
                    {
                        const auto l = values[static_cast<ASizeT>(std::countr_zero(lanes))];
                        secondBeside = max(secondBeside, min(brightestBeside, l));
                        brightestBeside = max(brightestBeside, l);
                    }
                }
                const auto sums = transpose(Float4x4(
                    lowerHalf(weightLanes) + upperHalf(weightLanes), lowerHalf(firstLanes) + upperHalf(firstLanes),
                    lowerHalf(secondLanes) + upperHalf(secondLanes), Zero<Float4>()
                ));
                auto moments = (sums.soaX + sums.soaW) + (sums.soaY + sums.soaZ);
                auto l = luminance[p];
                if (x(moments) >= OutlierNeighbours)
                {
                    const auto around = moments / xxxx(moments);
                    const auto spread = vectorization::sqrt(max(Zero<Float>(), z(around) - sqr(y(around))));
                    if (const auto limit =
                            max(secondBeside, y(around) + OutlierSpreads * spread + OutlierTolerance);
                        l > limit)
                    {
                        // it keeps its neighbours' mean, not the limit: the light above it isn't lost (below), and
                        // pixels left at the limit, the few bright ones among the others, lost light to the
                        // luminance weights (a slit behind rough glass a tenth of its light)
                        l = max(secondBeside, y(around));
                        limited[p] = l;
                    }
                }
                // with the pixel itself (its weight is 1)
                moments += Float4(One<Float>(), l, l * l, Zero<Float>());
                const auto mean = moments / xxxx(moments);
                const auto variance = max(Zero<Float>(), z(mean) - sqr(y(mean)));
                colors[p] = blend<false, false, false, true>(colors[p], Float4(variance));
            }
        }

        // the light above what the limited pixels keep stays beside the image (zero elsewhere), if there is any:
        // the passes spread it over its surface (filterPass)
        if (std::none_of(limited.begin(), limited.end(), [](const Float limit) { return !(limit < Zero<Float>()); }))
        {
            return;
        }
        layers.excess.assign(colors.size(), Zero<Float4>());
        layers.spectralExcess.assign(spectra.size(), Zero<Float8>());
        layers.present.assign(colors.size(), Zero<Float>());
#pragma omp parallel for
        for (int i = 0; i < static_cast<int>(colors.size()); ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            const auto limit = limited[index];
            if (limit < Zero<Float>())
            {
                continue;
            }
            // the colour at the kept luminance: l = y / (1 + y)
            const auto scale = limit * (One<Float>() - luminance[index]) / (luminance[index] * (One<Float>() - limit));
            const auto scaled = colors[index] * scale;
            layers.excess[index] = zeroW(colors[index] - scaled);
            layers.present[index] = One<Float>();
            colors[index] = blend<false, false, false, true>(scaled, colors[index]);
            if (!spectra.empty())
            {
                const auto scaledSpectrum = spectra[index] * Float8(scale);
                layers.spectralExcess[index] = spectra[index] - scaledSpectrum;
                spectra[index] = scaledSpectrum;
            }
            luminance[index] = limit;
        }
    }

    void ATrousDenoiser::varianceOfMeans(const HDRImage& moments, Pixels& colors) noexcept
    {
#pragma omp parallel for
        for (int i = 0; i < static_cast<int>(colors.size()); ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            const auto& m = moments[index];
            const auto count = x(m);
            const auto variance = count > One<Float>()
                                      ? max(Zero<Float>(), (z(m) - sqr(y(m)) / count) / (count - One<Float>()))
                                          / count
                                      : Zero<Float>();
            // the moments of a pixel that was no number (blackenUnusablePixels) aren't either: no variance, or the
            // luminance weights of the pixels around it would be no numbers
            const auto usable = variance - variance == Zero<Float>();
            colors[index] = blend<false, false, false, true>(colors[index], Float4(usable ? variance : Zero<Float>()));
        }
    }

    void ATrousDenoiser::contextGuide(
        const std::vector<Float>& luminance, const ASizeT contexts, std::vector<Float>& guide
    ) const
    {
        // the pixels' contexts, as values to gather
        auto& pixelContexts = workspace->pixelContexts;
        pixelContexts.resize(luminance.size());
#pragma omp parallel for
        for (int py = 0; py < height; ++py)
        {
            for (int px = 0; px < width; ++px)
            {
                const auto pixel = Size2(static_cast<Size2::ValueType>(px), static_cast<Size2::ValueType>(py));
                pixelContexts[indexOf(px, py)] = static_cast<Float>(pixelContext(pixel, contexts));
            }
        }
        const auto window = Window(VarianceRadius, 1, width, nullptr);
#pragma omp parallel for schedule(dynamic, 4)
        for (int py = 0; py < height; ++py)
        {
            Taps taps;
            for (int px = 0; px < width; ++px)
            {
                const auto p = indexOf(px, py);
                guide[p] = luminance[p];
                if (!seesSurface(p))
                {
                    continue;
                }
                gatherTaps(taps, window, px, py, nullptr, One<Float>());
                const auto own = Int8(static_cast<Int8::ValueType>(p));
                const auto ownContext = Float8(pixelContexts[p]);
                // the weights and weighted luminance of all neighbours and of those of the pixel's context
                auto all = Zero<Float8>();
                auto allWeights = Zero<Float8>();
                auto same = Zero<Float8>();
                auto sameWeights = Zero<Float8>();
                for (auto block = Zero<ASizeT>(); block < window.blocks; ++block)
                {
                    if (taps.valid[block] == Zero<UInt_32>())
                    {
                        continue;
                    }
                    const auto& indices = taps.indices[block];
                    // the pixel itself is the only tap with its index that weighs anything
                    const auto weights = select(indices == own, Zero<Float8>(), taps.weights[block]);
                    const auto values = weights * gather(luminance.data(), indices);
                    const auto sameContext = gather(pixelContexts.data(), indices) == ownContext;
                    all += values;
                    allWeights += weights;
                    same += select(sameContext, values, Zero<Float8>());
                    sameWeights += select(sameContext, weights, Zero<Float8>());
                }
                // the four sums in the lanes of one vector
                const auto sums = transpose(Float4x4(
                    lowerHalf(all) + upperHalf(all), lowerHalf(allWeights) + upperHalf(allWeights),
                    lowerHalf(same) + upperHalf(same), lowerHalf(sameWeights) + upperHalf(sameWeights)
                ));
                const auto totals = (sums.soaX + sums.soaW) + (sums.soaY + sums.soaZ);
                if (w(totals) > Zero<Float>())
                {
                    // the means of all (x) and of the context (z) in one division
                    const auto means = totals / yyww(totals);
                    guide[p] -= z(means) - x(means);
                }
            }
        }
    }

    // The 3 x 3 Gaussian is separable: along the rows first, 8 pixels at a time (the pixels before and after by
    // gathers, none beyond the row's ends), then along the columns, whose blocks lie one below the other. A pixel
    // that sees no surface weighs nothing, as a tap outside the image
    void ATrousDenoiser::smoothVariance(const Pixels& colors, Smoothing& smoothing) const noexcept
    {
        constexpr auto Lanes = static_cast<int>(Float8::SIZE);
        constexpr auto Components = static_cast<Int8::ValueType>(2);
        const auto* const depths = reinterpret_cast<const Float*>(normalDepth) + 3;
        const auto* const variances = reinterpret_cast<const Float*>(colors.data()) + 3;
        const auto blocks = static_cast<int>(smoothing.blocksPerRow);
        const auto lanes = Int8(0, 1, 2, 3, 4, 5, 6, 7);
        const auto laneColumns = Float8(0, 1, 2, 3, 4, 5, 6, 7);
        const auto last = Int8(width - 1);
        const auto side = Float8(Gaussian[0]);
        const auto middle = Float8(Gaussian[1]);
#pragma omp parallel for
        for (int py = 0; py < height; ++py)
        {
            const auto row = Int8(py * width);
            // after the row of zeros
            const auto first = (static_cast<ASizeT>(py) + One<ASizeT>()) * smoothing.blocksPerRow;
            auto* const rowVariances = smoothing.rowVariances.data() + first;
            auto* const rowWeights = smoothing.rowWeights.data() + first;
            for (int block = 0; block < blocks; ++block)
            {
                const auto columns = lanes + Int8(block * Lanes);
                const auto positions = laneColumns + Float8(static_cast<Float>(block * Lanes));
                const auto here = (row + min(columns, last)) << Components;
                const auto before = (row + max(columns - One<Int8>(), Zero<Int8>())) << Components;
                const auto after = (row + min(columns + One<Int8>(), last)) << Components;
                const auto seesHere = gather(depths, here) > Zero<Float8>();
                const auto seesBefore = (positions > Zero<Float8>()) & (gather(depths, before) > Zero<Float8>());
                const auto seesAfter = (positions < Float8(static_cast<Float>(width - 1)))
                                       & (gather(depths, after) > Zero<Float8>());
                rowVariances[block] = (select(seesBefore, side * gather(variances, before), Zero<Float8>())
                                       + select(seesHere, middle * gather(variances, here), Zero<Float8>()))
                                      + select(seesAfter, side * gather(variances, after), Zero<Float8>());
                rowWeights[block] =
                    (select(seesBefore, side, Zero<Float8>()) + select(seesHere, middle, Zero<Float8>()))
                    + select(seesAfter, side, Zero<Float8>());
            }
        }
        const auto sigma = Float8(LuminanceSigma);
        const auto epsilon = Float8(LuminanceEpsilon);
#pragma omp parallel for
        for (int py = 0; py < height; ++py)
        {
            // the rows above, of and below the pixels' (the first is the row of zeros above the image)
            const auto first = static_cast<ASizeT>(py) * smoothing.blocksPerRow;
            const auto* const rowVariances = smoothing.rowVariances.data() + first;
            const auto* const rowWeights = smoothing.rowWeights.data() + first;
            auto* const scales = smoothing.scales.data() + first;
            for (int block = 0; block < blocks; ++block)
            {
                const auto variance = (side * rowVariances[block] + middle * rowVariances[block + blocks])
                                      + side * rowVariances[block + 2 * blocks];
                // a pixel that sees no surface may have none: no number, which no pass reads
                const auto weight =
                    (side * rowWeights[block] + middle * rowWeights[block + blocks])
                    + side * rowWeights[block + 2 * blocks];
                scales[block] = sigma * vectorization::sqrt(variance / weight) + epsilon;
            }
        }
    }

    void ATrousDenoiser::filterPass(
        const int step, const Layers& layersIn, const std::vector<Float>& luminance, const Smoothing& smoothing,
        Layers& layersOut
    ) const noexcept
    {
        const auto& in = layersIn.colors;
        const auto& spectraIn = layersIn.spectra;
        auto& out = layersOut.colors;
        auto& spectraOut = layersOut.spectra;
        const auto filtersSpectra = !spectraIn.empty();
        const auto spreadsExcess = !layersIn.excess.empty();
        const auto spreadsSpectra = !layersIn.spectralExcess.empty();
        const auto window = Window(2, step, width, Kernel.data());
        constexpr auto Components = static_cast<Int8::ValueType>(2);
        const auto* const variances = reinterpret_cast<const Float*>(in.data()) + 3;
#pragma omp parallel for schedule(dynamic, 4)
        for (int py = 0; py < height; ++py)
        {
            Taps taps;
            for (int px = 0; px < width; ++px)
            {
                const auto p = indexOf(px, py);
                if (!seesSurface(p))
                {
                    out[p] = in[p];
                    if (filtersSpectra)
                    {
                        spectraOut[p] = spectraIn[p];
                    }
                    if (spreadsExcess)
                    {
                        layersOut.excess[p] = Zero<Float4>();
                        layersOut.present[p] = Zero<Float>();
                    }
                    if (spreadsSpectra)
                    {
                        layersOut.spectralExcess[p] = Zero<Float8>();
                    }
                    continue;
                }
                // the variance at p smoothed by the 3 x 3 Gaussian, for the luminance weight
                const auto luminanceScale = smoothing.scaleAt(px, py);

                gatherTaps(taps, window, px, py, luminance.data(), luminanceScale);
                // colour sum (x, y, z), and weight sum (x), squared weights' variance sum (y)
                auto sum = Zero<Float4>();
                // The weights' and the variance's sums in lanes (one gather of the variances per block). The colours
                // tap by tap, a sum per block: one sum over all taps is a chain of 25 FMAs, and their sums by
                // gathers of the channels (three more per block) took a tenth longer than this loop. The spectra
                // below keep their one sum: a sum per block gained nothing there
                auto weightLanes = Zero<Float8>();
                auto varianceLanes = Zero<Float8>();
                for (auto block = Zero<ASizeT>(); block < window.blocks; ++block)
                {
                    if (taps.valid[block] == Zero<UInt_32>())
                    {
                        continue;
                    }
                    const auto& blockWeights = taps.weights[block];
                    weightLanes += blockWeights;
                    varianceLanes +=
                        blockWeights * blockWeights * gather(variances, taps.indices[block] << Components);
                    auto blockSum = Zero<Float4>();
                    for (auto lanes = taps.valid[block]; lanes != Zero<UInt_32>(); lanes &= lanes - One<UInt_32>())
                    {
                        const auto lane = static_cast<ASizeT>(std::countr_zero(lanes));
                        blockSum = multiplyAdd(
                            Float4(blockWeights[lane]), in[static_cast<ASizeT>(taps.indices[block][lane])], blockSum
                        );
                    }
                    sum += blockSum;
                }
                // p itself weighs 9/64: the weight sum isn't 0
                const auto weightSum = horizontalSum(weightLanes);
                const auto variance = horizontalSum(varianceLanes) / sqr(weightSum);
                out[p] = blend<false, false, false, true>(sum / Float4(weightSum), Float4(variance));
                if (filtersSpectra)
                {
                    // the same taps and weights: the spectra stay the colours'
                    auto spectralSum = Zero<Float8>();
                    for (auto block = Zero<ASizeT>(); block < window.blocks; ++block)
                    {
                        for (auto lanes = taps.valid[block]; lanes != Zero<UInt_32>(); lanes &= lanes - One<UInt_32>())
                        {
                            const auto lane = static_cast<ASizeT>(std::countr_zero(lanes));
                            spectralSum = multiplyAdd(
                                Float8(taps.weights[block][lane]),
                                spectraIn[static_cast<ASizeT>(taps.indices[block][lane])], spectralSum
                            );
                        }
                    }
                    spectraOut[p] = spectralSum / Float8(weightSum);
                }
                if (!spreadsExcess)
                {
                    continue;
                }
                // The light above the limits by the same weights: the image's, whose luminance is without that light,
                // so the pixels' own brightness doesn't keep it where it is, and it spreads over its surface as the
                // image's noise does, up to the image's edges. Most pixels have none of it among their taps in the
                // first passes
                auto present = Zero<Float8>();
                for (auto block = Zero<ASizeT>(); block < window.blocks; ++block)
                {
                    present += taps.weights[block] * gather(layersIn.present.data(), taps.indices[block]);
                }
                if (!anyTrue(present > Zero<Float8>()))
                {
                    layersOut.excess[p] = Zero<Float4>();
                    layersOut.present[p] = Zero<Float>();
                    if (spreadsSpectra)
                    {
                        layersOut.spectralExcess[p] = Zero<Float8>();
                    }
                    continue;
                }
                const auto perWeights = One<Float>() / weightSum;
                auto excessSum = Zero<Float4>();
                auto spectralExcessSum = Zero<Float8>();
                for (auto block = Zero<ASizeT>(); block < window.blocks; ++block)
                {
                    for (auto lanes = taps.valid[block]; lanes != Zero<UInt_32>(); lanes &= lanes - One<UInt_32>())
                    {
                        const auto lane = static_cast<ASizeT>(std::countr_zero(lanes));
                        const auto q = static_cast<ASizeT>(taps.indices[block][lane]);
                        if (!(layersIn.present[q] > Zero<Float>()))
                        {
                            continue;
                        }
                        const auto weight = taps.weights[block][lane];
                        excessSum = multiplyAdd(Float4(weight), layersIn.excess[q], excessSum);
                        if (spreadsSpectra)
                        {
                            spectralExcessSum =
                                multiplyAdd(Float8(weight), layersIn.spectralExcess[q], spectralExcessSum);
                        }
                    }
                }
                layersOut.excess[p] = excessSum * perWeights;
                layersOut.present[p] = One<Float>();
                if (spreadsSpectra)
                {
                    layersOut.spectralExcess[p] = spectralExcessSum * Float8(perWeights);
                }
            }
        }
    }
}
