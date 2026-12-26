#include "raytracing/FogImage.h"
#include "../stdafx.h"

#include <algorithm>
#include <limits>

namespace raytracer
{
    namespace
    {
        // the taps of a pass: a B3 spline's five, the last lanes unused
        constexpr auto Taps = 5;
        constexpr auto FirstTap = -2;
        const auto Kernel = Float8(
            static_cast<Float>(1.0 / 16.0), static_cast<Float>(4.0 / 16.0), static_cast<Float>(6.0 / 16.0),
            static_cast<Float>(4.0 / 16.0), static_cast<Float>(1.0 / 16.0), Zero<Float>(), Zero<Float>(), Zero<Float>()
        );
        const auto TapOffsets = Int8(-2, -1, 0, 1, 2, 0, 0, 0);

        // the lanes of a pixel's record
        constexpr ASizeT CountLane = 3;
        constexpr ASizeT DepthLane = 4;
        constexpr ASizeT DepthCountLane = 5;
        constexpr ASizeT ExpectedLane = 6;
    }

    void FogImage::prepare(const Size2& resolutionIn, const bool spectral)
    {
        resolution = resolutionIn;
        const auto pixels = x(resolutionIn) * y(resolutionIn);
        lights.resize(pixels);
        filteredLights.resize(pixels);
        depths.resize(pixels);
        expectations.resize(pixels);
        spectra.resize(spectral ? pixels : Zero<ASizeT>());
        filteredSpectra.resize(spectra.size());
    }

    const Size2& FogImage::getResolution() const noexcept
    {
        return resolution;
    }

    void FogImage::clear(const ASizeT index) noexcept
    {
        lights[index] = Zero<Float8>();
        if (!spectra.empty())
        {
            spectra[index] = Zero<Float8>();
        }
    }

    void FogImage::add(
        const ASizeT index, const Float4& rgb, const Float8& bins, const Float expected, const Float depth
    ) noexcept
    {
        const auto deep = depth > Zero<Float>();
        lights[index] += Float8(
            blend<false, false, false, true>(rgb, One<Float4>()),
            Float4(depth, deep ? One<Float>() : Zero<Float>(), expected, Zero<Float>())
        );
        if (!spectra.empty())
        {
            spectra[index] += bins;
        }
    }

    Float4 FogImage::meanOf(const ASizeT index) const noexcept
    {
        const auto light = lowerHalf(lights[index]);
        return zeroW(light) / max(wwww(light), One<Float4>());
    }

    void FogImage::addFiltered(HDRImage& image, SpectralImage* const spectralImage)
    {
        const auto pixels = static_cast<int>(lights.size());
#pragma omp parallel for
        for (int i = 0; i < pixels; ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            auto& light = lights[index];
            const auto depthCount = light[DepthCountLane];
            depths[index] = depthCount > Zero<Float>() ? light[DepthLane] / depthCount : Zero<Float>();
            const auto perSample = Float8(One<Float>() / std::max(light[CountLane], One<Float>()));
            light *= perSample;
            expectations[index] = light[ExpectedLane];
            if (!spectra.empty())
            {
                spectra[index] *= perSample;
            }
        }
        for (auto pass = Zero<ASizeT>(); pass < Passes; ++pass)
        {
            filter(1 << pass, true);
            filter(1 << pass, false);
        }
        auto* const output = image.getData();
#pragma omp parallel for
        for (int i = 0; i < pixels; ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            // (where no light is expected around the pixel, there is none)
            const auto expected = lights[index][ExpectedLane];
            const auto share = expected > Zero<Float>() ? expectations[index] / expected : One<Float>();
            store(Float4(output + index) + zeroW(lowerHalf(lights[index])) * Float4(share), output + index);
            if (spectralImage)
            {
                (*spectralImage)[index] += spectra[index] * Float8(share);
            }
        }
    }

    void FogImage::filter(const int step, const bool alongRows) noexcept
    {
        const auto width = static_cast<int>(x(resolution));
        const auto height = static_cast<int>(y(resolution));
        const auto stride = alongRows ? 1 : width;
        const auto offsets = TapOffsets * Int8(step * stride);
        const auto filtersSpectra = !spectra.empty();
#pragma omp parallel for schedule(dynamic, 4)
        for (int py = 0; py < height; ++py)
        {
            for (int px = 0; px < width; ++px)
            {
                const auto p = static_cast<ASizeT>(py) * static_cast<ASizeT>(width) + static_cast<ASizeT>(px);
                const auto depth = depths[p];
                if (!(depth > Zero<Float>()))
                {
                    // no fog, no light
                    filteredLights[p] = lights[p];
                    if (filtersSpectra)
                    {
                        filteredSpectra[p] = spectra[p];
                    }
                    continue;
                }
                // the taps outside the image take the pixel itself, with no weight
                const auto place = alongRows ? px : py;
                const auto end = alongRows ? width : height;
                const auto places = TapOffsets * Int8(step) + Int8(place);
                const auto inside = (places > NegativeOne<Int8>()) & (places < Int8(end));
                const auto indices = Int8(static_cast<Int_32>(p)) + (offsets & inside);
                const auto differences =
                    (gather(depths.data(), indices) - Float8(depth)) * Float8(One<Float>() / (DepthTolerance * depth));
                const auto falloff = max(One<Float8>() - differences * differences, Zero<Float8>());
                // (the difference per the sum: 0 for the same, 1/3 for twice as much)
                const auto expected = gather(expectations.data(), indices);
                const auto contrasts = (expected - Float8(expectations[p]))
                    / max(expected + Float8(expectations[p]), Float8(std::numeric_limits<Float>::min()))
                    * Float8(One<Float>() / ContrastTolerance);
                const auto likeness = max(One<Float8>() - contrasts * contrasts, Zero<Float8>());
                const auto weights =
                    select(inside, Kernel * falloff * falloff * likeness * likeness, Zero<Float8>());
                auto light = Zero<Float8>();
                auto spectrum = Zero<Float8>();
                for (auto tap = 0; tap < Taps; ++tap)
                {
                    const auto weight = weights[static_cast<ASizeT>(tap)];
                    if (!(weight > Zero<Float>()))
                    {
                        continue;
                    }
                    const auto q = static_cast<ASizeT>(static_cast<int>(p) + (tap + FirstTap) * step * stride);
                    light = multiplyAdd(lights[q], Float8(weight), light);
                    if (filtersSpectra)
                    {
                        spectrum = multiplyAdd(spectra[q], Float8(weight), spectrum);
                    }
                }
                // (the pixel's own weight is 6/16: the sum isn't 0)
                const auto perWeight = Float8(One<Float>() / horizontalSum(weights));
                filteredLights[p] = light * perWeight;
                if (filtersSpectra)
                {
                    filteredSpectra[p] = spectrum * perWeight;
                }
            }
        }
        std::swap(lights, filteredLights);
        std::swap(spectra, filteredSpectra);
    }
}
