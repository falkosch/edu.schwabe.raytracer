#include "raytracing/ATrousDenoiser.h"
#include "../stdafx.h"
#include "raytracing/common/float_array.h"

#include <limits>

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

        // A pixel of a single sub-sample is limited to its neighbours' mean compressed luminance plus this many of
        // their standard deviations and OutlierTolerance, where the neighbours of its surface weigh at least
        // OutlierNeighbours pixels. 2.5 spreads: 3 leave specks on a noisy surface (the far side's light of a
        // subsurface material), 2 take a third of a line one pixel wide.
        constexpr auto OutlierSpreads = static_cast<Float>(2.5);
        constexpr auto OutlierTolerance = static_cast<Float>(0.02);
        constexpr auto OutlierNeighbours = static_cast<Float>(8);

        // the guides' weight from which a pixel next to another lies on its surface (a slope's depth term alone
        // leaves 0.37)
        constexpr auto SameSurfaceWeight = static_cast<Float>(0.1);

        // keeps the luminance weight finite where the variance is 0
        constexpr auto LuminanceEpsilon = static_cast<Float>(1e-4);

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
    }

    struct ATrousDenoiser::Taps
    {
        // the variance window's 49 taps, rounded up to whole lanes
        static constexpr ASizeT Capacity = 56;

        ASizeT indices[Capacity];
        alignas(YMM_ALIGNMENT) Float cosines[Capacity];
        alignas(YMM_ALIGNMENT) Float depthDifferences[Capacity];
        alignas(YMM_ALIGNMENT) Float expectedDepthDifferences[Capacity];
        alignas(YMM_ALIGNMENT) Float albedoDifferences[Capacity];
        alignas(YMM_ALIGNMENT) Float luminanceDifferences[Capacity];
        alignas(YMM_ALIGNMENT) Float kernels[Capacity];
        // the taps' weights in blocks of lanes (weight() reads one)
        Float8 weights[Capacity / Float8::SIZE];
        ASizeT count = Zero<ASizeT>();

        // A tap's weight, after computeWeights
        [[nodiscard]] Float weight(const ASizeT tap) const noexcept
        {
            return weights[tap / Float8::SIZE][tap % Float8::SIZE];
        }

        // The taps' weights: the kernel times max(0, cosine)^128 (the normals) times the exponential of the depth
        // difference per the expected one, the albedo difference per AlbedoSigma and the luminance difference per
        // luminanceScale, one exp per 8 taps
        void computeWeights(const Float luminanceScale) noexcept
        {
            // the last lanes' unused taps weigh nothing and divide nothing by 0
            for (auto i = count; i % Float8::SIZE != Zero<ASizeT>(); ++i)
            {
                cosines[i] = depthDifferences[i] = albedoDifferences[i] = luminanceDifferences[i] = kernels[i] =
                    Zero<Float>();
                expectedDepthDifferences[i] = One<Float>();
            }
            const auto perLuminanceScale = Float8(luminanceScale);
            const auto perAlbedoSigma = Float8(One<Float>() / AlbedoSigma);
            for (auto i = Zero<ASizeT>(); i < count; i += Float8::SIZE)
            {
                auto normalFactor = max(Zero<Float8>(), Float8(cosines + i));
                for (auto squaring = 0; squaring < NormalPowerSquarings; ++squaring)
                {
                    normalFactor *= normalFactor;
                }
                const auto depthTerm = Float8(depthDifferences + i) / Float8(expectedDepthDifferences + i);
                const auto luminanceTerm = Float8(luminanceDifferences + i) / perLuminanceScale;
                const auto exponent =
                    multiplyAdd(Float8(albedoDifferences + i), perAlbedoSigma, depthTerm) + luminanceTerm;
                weights[i / Float8::SIZE] = Float8(kernels + i) * normalFactor * exp(-exponent);
            }
        }
    };

    ATrousDenoiser::ATrousDenoiser(const HDRImage& guides, const HDRImage& albedos)
        : normalDepth(guides.getData()), albedo(albedos.getData()),
          width(static_cast<int>(x(guides.getResolution()))), height(static_cast<int>(y(guides.getResolution()))),
          gradientX(static_cast<ASizeT>(width) * static_cast<ASizeT>(height)), gradientY(gradientX.size())
    {
#pragma omp parallel for
        for (int py = 0; py < height; ++py)
        {
            for (int px = 0; px < width; ++px)
            {
                const auto index = indexOf(px, py);
                gradientX[index] = oneSidedDifference(px, py, 1, 0);
                gradientY[index] = oneSidedDifference(px, py, 0, 1);
            }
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

    void ATrousDenoiser::denoise(HDRImage& image, const HDRImage* const moments) const
    {
        const auto count = static_cast<ASizeT>(width) * static_cast<ASizeT>(height);
        auto colors = Pixels(image.getData(), image.getData() + count);
        auto filtered = Pixels(count);
        auto luminance = std::vector<Float>(count);

        computeLuminance(colors, luminance);
        if (moments)
        {
            varianceOfMeans(*moments, colors);
        }
        else
        {
            estimateVariance(luminance, colors);
        }
        for (auto pass = 0; pass < Passes; ++pass)
        {
            filterPass(1 << pass, colors, luminance, filtered);
            std::swap(colors, filtered);
            computeLuminance(colors, luminance);
        }

#pragma omp parallel for
        for (int i = 0; i < static_cast<int>(count); ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            image[index] = blend<false, false, false, true>(colors[index], image[index]);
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

    void ATrousDenoiser::addTap(
        Taps& taps, const ASizeT p, const ASizeT q, const int dx, const int dy, const Float kernel,
        const Float luminanceDifference
    ) const noexcept
    {
        const auto i = taps.count++;
        const auto depthP = w(normalDepth[p]);
        taps.indices[i] = q;
        taps.cosines[i] = dot3(normalDepth[p], normalDepth[q]);
        taps.depthDifferences[i] = vectorization::abs(w(normalDepth[q]) - depthP);
        taps.expectedDepthDifferences[i] =
            DepthSigma * (gradientX[p] * static_cast<Float>(dx < 0 ? -dx : dx)
                + gradientY[p] * static_cast<Float>(dy < 0 ? -dy : dy))
            + DepthTolerance * depthP;
        taps.albedoDifferences[i] = max3(vectorization::abs(albedo[q] - albedo[p]));
        taps.luminanceDifferences[i] = luminanceDifference;
        taps.kernels[i] = kernel;
    }

    void ATrousDenoiser::estimateVariance(std::vector<Float>& luminance, Pixels& colors) const noexcept
    {
        // the pixels' limited luminance: applied after all pixels have seen their neighbours as they came
        auto limited = std::vector<Float>(luminance.size(), NegativeOne<Float>());
#pragma omp parallel for
        for (int py = 0; py < height; ++py)
        {
            for (int px = 0; px < width; ++px)
            {
                const auto p = indexOf(px, py);
                if (!seesSurface(p))
                {
                    continue;
                }
                Taps taps;
                auto own = Zero<ASizeT>();
                for (auto dy = -VarianceRadius; dy <= VarianceRadius; ++dy)
                {
                    for (auto dx = -VarianceRadius; dx <= VarianceRadius; ++dx)
                    {
                        if (inside(px + dx, py + dy) && seesSurface(indexOf(px + dx, py + dy)))
                        {
                            if (dx == 0 && dy == 0)
                            {
                                own = taps.count;
                            }
                            addTap(taps, p, indexOf(px + dx, py + dy), dx, dy, One<Float>(), Zero<Float>());
                        }
                    }
                }
                taps.computeWeights(One<Float>());
                // weight, weight * l, weight * l^2 of the neighbours
                auto moments = Zero<Float4>();
                // the brightest of the pixels next to it on its surface: a highlight's peak has neighbours near it
                auto brightestBeside = Zero<Float>();
                for (auto tap = Zero<ASizeT>(); tap < taps.count; ++tap)
                {
                    if (tap == own)
                    {
                        continue;
                    }
                    const auto l = luminance[taps.indices[tap]];
                    const auto offset = static_cast<int>(taps.indices[tap]) - static_cast<int>(p);
                    const auto rowOffset = offset + 1 + (offset < -1 ? width : offset > 1 ? -width : 0);
                    if (rowOffset >= 0 && rowOffset <= 2 && taps.weight(tap) > SameSurfaceWeight)
                    {
                        brightestBeside = max(brightestBeside, l);
                    }
                    moments = multiplyAdd(
                        Float4(taps.weight(tap)), Float4(One<Float>(), l, l * l, Zero<Float>()), moments
                    );
                }
                auto l = luminance[p];
                if (x(moments) >= OutlierNeighbours)
                {
                    const auto around = moments / xxxx(moments);
                    const auto spread = vectorization::sqrt(max(Zero<Float>(), z(around) - sqr(y(around))));
                    if (const auto limit =
                            max(brightestBeside, y(around) + OutlierSpreads * spread + OutlierTolerance);
                        l > limit)
                    {
                        l = limit;
                        limited[p] = limit;
                    }
                }
                // with the pixel itself (its weight is 1)
                moments += Float4(One<Float>(), l, l * l, Zero<Float>());
                const auto mean = moments / xxxx(moments);
                const auto variance = max(Zero<Float>(), z(mean) - sqr(y(mean)));
                colors[p] = blend<false, false, false, true>(colors[p], Float4(variance));
            }
        }

#pragma omp parallel for
        for (int i = 0; i < static_cast<int>(colors.size()); ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            const auto limit = limited[index];
            if (limit < Zero<Float>())
            {
                continue;
            }
            // the colour at the limit's luminance: l = y / (1 + y)
            const auto scale = limit * (One<Float>() - luminance[index]) / (luminance[index] * (One<Float>() - limit));
            colors[index] = blend<false, false, false, true>(colors[index] * scale, colors[index]);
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
            colors[index] = blend<false, false, false, true>(colors[index], Float4(variance));
        }
    }

    void ATrousDenoiser::filterPass(
        const int step, const Pixels& in, const std::vector<Float>& luminance, Pixels& out
    ) const noexcept
    {
#pragma omp parallel for
        for (int py = 0; py < height; ++py)
        {
            for (int px = 0; px < width; ++px)
            {
                const auto p = indexOf(px, py);
                if (!seesSurface(p))
                {
                    out[p] = in[p];
                    continue;
                }
                // the variance at p smoothed by the 3 x 3 Gaussian, for the luminance weight
                auto smoothed = Zero<Float4>();
                for (auto dy = -1; dy <= 1; ++dy)
                {
                    for (auto dx = -1; dx <= 1; ++dx)
                    {
                        if (inside(px + dx, py + dy) && seesSurface(indexOf(px + dx, py + dy)))
                        {
                            const auto weight = Gaussian[dx + 1] * Gaussian[dy + 1];
                            smoothed +=
                                Float4(weight, weight * w(in[indexOf(px + dx, py + dy)]), Zero<Float>(), Zero<Float>());
                        }
                    }
                }
                const auto luminanceScale =
                    LuminanceSigma * vectorization::sqrt(y(smoothed) / x(smoothed)) + LuminanceEpsilon;

                Taps taps;
                for (auto ky = 0; ky < 5; ++ky)
                {
                    for (auto kx = 0; kx < 5; ++kx)
                    {
                        const auto dx = (kx - 2) * step;
                        const auto dy = (ky - 2) * step;
                        if (inside(px + dx, py + dy) && seesSurface(indexOf(px + dx, py + dy)))
                        {
                            const auto q = indexOf(px + dx, py + dy);
                            addTap(
                                taps, p, q, dx, dy, Kernel[kx] * Kernel[ky],
                                vectorization::abs(luminance[q] - luminance[p])
                            );
                        }
                    }
                }
                taps.computeWeights(luminanceScale);
                // colour sum (x, y, z), and weight sum (x), squared weights' variance sum (y)
                auto sum = Zero<Float4>();
                auto weights = Zero<Float4>();
                for (auto tap = Zero<ASizeT>(); tap < taps.count; ++tap)
                {
                    const auto& color = in[taps.indices[tap]];
                    const auto weight = Float4(taps.weight(tap));
                    sum = multiplyAdd(weight, color, sum);
                    const auto varianceTerm =
                        Float4(One<Float>(), taps.weight(tap) * w(color), Zero<Float>(), Zero<Float>());
                    weights = multiplyAdd(weight, varianceTerm, weights);
                }
                // p itself weighs 9/64: the weight sum isn't 0
                const auto variance = y(weights) / sqr(x(weights));
                out[p] = blend<false, false, false, true>(sum / xxxx(weights), Float4(variance));
            }
        }
    }
}
