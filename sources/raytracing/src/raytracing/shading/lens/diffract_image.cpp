#include "raytracing/shading/lens/diffract_image.h"
#include "../../../stdafx.h"

#include "raytracing/common/HDRImage.h"
#include "raytracing/common/SpectralImage.h"
#include "raytracing/shading/color/primaries.h"
#include "raytracing/shading/color/rgb_luminance.h"
#include "raytracing/shading/lens/DiffractionKernel.h"
#include "raytracing/shading/spectral/SignalContext.h"
#include "raytracing/shading/spectral/spectrum.h"
#include "raytracing/shading/spectral/conversion.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // What the pixels below the cap would give each other at most, and the light beyond the reach, per the
        // image's level
        constexpr auto UnspreadShare = static_cast<Float>(1.0 / 64);
        constexpr auto UnseenShare = static_cast<Float>(1.0 / 256);

        // Rows per piece of work
        constexpr int RowsAtOnce = 4;

        // The most additions of a pixel's light to another: a filter that would take more reaches less farthest
        constexpr auto MostWork = static_cast<Float>(4e9);

        // The filters of one image: each reaches a quarter as far as the one before. A source takes the shortest that
        // reaches as far as its own light shows, so that the many sources that are just above the cap cost a few
        // pixels around them each (an image of which nearly every pixel is one, at f/8 and beyond, took 85 ms with
        // one filter for all)
        constexpr auto MostKernels = ASizeT{4};
        constexpr auto ReachStep = ASizeT{4};

        // A pixel that spreads light, what it spreads (per bin, or X, Y and Z), and how far that shows if all pixels
        // around it are as bright: the share beyond a distance times its light (a bright area's glow beside its edge
        // falls off by the distance alone; brighter sources around have a longer reach of their own)
        struct Source
        {
            Float8 light;
            ASizeT column;
            Float reach;
        };

        using Sources = std::vector<Source, AlignedAllocator<Source>>;

        // The sums of a row's sources' luminance above the cap, and the most of one
        struct RowLight
        {
            Float sum{};
            Float most{};
        };

        // The luminances of four pixels
        [[nodiscard]] Float4 luminances(const Float4* const pixels) noexcept
        {
            const auto channels = transpose(Float4x4(pixels[0], pixels[1], pixels[2], pixels[3]));
            return channels.soaX * Float4(static_cast<Float>(0.2126)) + channels.soaY * Float4(static_cast<Float>(0.7152))
                + channels.soaZ * Float4(static_cast<Float>(0.0722));
        }

        // The image's level: the squared mean of the roots of its pixels' luminances
        [[nodiscard]] Float levelOf(const HDRImage& image)
        {
            const auto resolution = image.getResolution();
            const auto width = static_cast<ASizeT>(x(resolution));
            const auto rows = static_cast<int>(y(resolution));
            std::vector<Float> sums(static_cast<ASizeT>(rows));
#pragma omp parallel for
            for (int row = 0; row < rows; ++row)
            {
                const auto* const pixels = image.getData() + static_cast<ASizeT>(row) * width;
                auto sum = Zero<Float4>();
                auto column = Zero<ASizeT>();
                for (; column + 4 <= width; column += 4)
                {
                    // (a pixel that is no number counts as black)
                    sum += sqrt(max(luminances(pixels + column), Zero<Float4>()));
                }
                auto rest = Zero<Float>();
                for (; column < width; ++column)
                {
                    rest += vectorization::sqrt(std::max(color::rgbLuminance(pixels[column]), Zero<Float>()));
                }
                sums[static_cast<ASizeT>(row)] = horizontalSum(sum) + rest;
            }
            auto sum = Zero<Float>();
            for (const auto rowSum : sums)
            {
                sum += rowSum;
            }
            const auto mean = sum / static_cast<Float>(width * static_cast<ASizeT>(rows));
            return mean * mean;
        }

        // The mean wavelengths of X, Y and Z for white light (the lanes beyond: Y's)
        [[nodiscard]] Float8 tristimulusWavelengths(const SpectralImage& bins) noexcept
        {
            const auto context = spectral::makeBinnedXYZContext();
            auto weighed = Zero<Float4>();
            auto sum = Zero<Float4>();
            for (auto bin = Zero<ASizeT>(); bin < Float8::SIZE; ++bin)
            {
                auto only = Zero<Float8>();
                only[bin] = One<Float>();
                const auto xyz = spectral::spectrumToXYZ(spectral::Spectrum{only}, context);
                weighed += xyz * Float4(bins.binCenter(bin));
                sum += xyz;
            }
            const auto means = weighed / sum;
            return Float8(blend<false, false, false, true>(means, yyyy(means)), yyyy(means));
        }

        // How farthest the light of the sources still shows: beyond r a pixel gets at most the brightest source's light
        // times the share beyond r (all pixels around it as bright), and at most all sources' light times the share of
        // one pixel at r
        [[nodiscard]] Float shownReach(const shading::ApertureShape& aperture, const Float strength,
                                       const RowLight& light, const Float unseen) noexcept
        {
            const auto byBrightest = light.most * strength / unseen;
            const auto rays = DiffractionKernel::rayCount(aperture);
            const auto byAll = rays == Zero<ASizeT>()
                                   ? std::cbrt(light.sum * strength / (Two<Float>() * Pi<Float>() * unseen))
                                   : vectorization::sqrt(light.sum * strength / (static_cast<Float>(rays) * unseen));
            return std::min(byBrightest, byAll);
        }

        // About how many pixels a filter of the reach gives light to
        [[nodiscard]] Float tapsOf(const shading::ApertureShape& aperture, const Float reach) noexcept
        {
            const auto rays = DiffractionKernel::rayCount(aperture);
            return rays == Zero<ASizeT>() ? Pi<Float>() * reach * reach
                                          : static_cast<Float>(3) * static_cast<Float>(rays) * reach;
        }
    }

    DiffractionResult diffractImage(
        HDRImage& image, SpectralImage* const spectra, const shading::ApertureShape& aperture, const Float pixelPhase
    )
    {
        const auto resolution = image.getResolution();
        const auto width = static_cast<ASizeT>(x(resolution));
        const auto height = static_cast<ASizeT>(y(resolution));
        const auto rows = static_cast<int>(height);
        if (width == Zero<ASizeT>() || height == Zero<ASizeT>() || !(pixelPhase > Zero<Float>()))
        {
            return {};
        }
        // the wavelengths of the lanes: the bins', or those of X, Y and Z
        auto wavelengths = Zero<Float8>();
        if (spectra)
        {
            for (auto bin = Zero<ASizeT>(); bin < Float8::SIZE; ++bin)
            {
                wavelengths[bin] = spectra->binCenter(bin);
            }
        }
        else
        {
            wavelengths = tristimulusWavelengths(SpectralImage());
        }
        const auto phases = Float8(pixelPhase) / wavelengths;
        const auto strengths = DiffractionKernel::strengths(aperture, phases);
        // (the strongest of the lanes)
        const auto strength = x1(maxv(strengths));

        const auto level = levelOf(image);
        if (!(level > Zero<Float>()) || !std::isfinite(level))
        {
            return {};
        }
        // (at most all of a pixel's light leaves it: the share beyond half a pixel)
        const auto cap = level * UnspreadShare / std::min(Two<Float>() * strength, One<Float>());

        // the pixels above the cap, row by row, with the part of their light above it
        const auto toXYZ = color::sRGBLinearToXYZ();
        const auto unseen = level * UnseenShare;
        std::vector<Sources> sources(height);
        std::vector<RowLight> lights(height);
#pragma omp parallel for schedule(dynamic, RowsAtOnce)
        for (int index = 0; index < rows; ++index)
        {
            const auto row = static_cast<ASizeT>(index);
            const auto* const pixels = image.getData() + row * width;
            auto& light = lights[row];
            for (auto column = Zero<ASizeT>(); column < width; ++column)
            {
                const auto luminance = color::rgbLuminance(pixels[column]);
                // (no source either: a pixel that is no number)
                if (!(luminance > cap) || !std::isfinite(luminance))
                {
                    continue;
                }
                const auto above = luminance - cap;
                const auto all = spectra ? (*spectra)[row * width + column]
                                         : Float8(zeroW(toXYZ * zeroW(pixels[column])), Zero<Float4>());
                sources[row].push_back({all * Float8(above / luminance), column, above * strength / unseen});
                light.sum += above;
                light.most = std::max(light.most, above);
            }
        }
        auto light = RowLight();
        auto count = Zero<ASizeT>();
        for (auto row = Zero<ASizeT>(); row < height; ++row)
        {
            light.sum += lights[row].sum;
            light.most = std::max(light.most, lights[row].most);
            count += sources[row].size();
        }
        if (count == Zero<ASizeT>())
        {
            return {};
        }
        auto farthest = std::min(shownReach(aperture, strength, light, unseen),
                            static_cast<Float>(std::max(width, height)));
        while (farthest > One<Float>() && static_cast<Float>(count) * tapsOf(aperture, farthest) > MostWork)
        {
            farthest *= Half<Float>();
        }
        if (!(farthest >= One<Float>()))
        {
            return {};
        }
        // the filters, the farthest first, and each row's sources sorted by the filter they take
        std::vector<DiffractionKernel> kernels;
        kernels.reserve(MostKernels);
        for (auto reach = static_cast<ASizeT>(std::ceil(farthest)); kernels.size() < MostKernels;
             reach = (reach + ReachStep - 1) / ReachStep)
        {
            kernels.emplace_back(aperture, phases, reach);
            if (reach <= Two<ASizeT>())
            {
                break;
            }
        }
        const auto kernelCount = kernels.size();
        const auto kernelOf = [&kernels, kernelCount](const Source& source) noexcept
        {
            auto kernel = kernelCount - 1;
            while (kernel > Zero<ASizeT>() && static_cast<Float>(kernels[kernel].getReach()) < source.reach)
            {
                --kernel;
            }
            return kernel;
        };
        // (where a row's sources of each filter begin)
        std::vector<std::array<ASizeT, MostKernels + 1>> starts(height);
#pragma omp parallel for schedule(dynamic, RowsAtOnce)
        for (int index = 0; index < rows; ++index)
        {
            const auto row = static_cast<ASizeT>(index);
            auto& ofRow = sources[row];
            auto begin = ofRow.begin();
            for (auto kernel = Zero<ASizeT>(); kernel < MostKernels; ++kernel)
            {
                starts[row][kernel] = static_cast<ASizeT>(begin - ofRow.begin());
                if (kernel < kernelCount)
                {
                    begin = std::partition(begin, ofRow.end(), [&kernelOf, kernel](const Source& source) noexcept
                    {
                        return kernelOf(source) == kernel;
                    });
                }
            }
            starts[row][MostKernels] = ofRow.size();
        }

        // what each pixel gains and loses: its rows take the light of the sources in the rows around
        SpectralImage::Pixels changes(width * height, Zero<Float8>());
        const auto lastColumn = static_cast<int>(width) - 1;
#pragma omp parallel for schedule(dynamic, RowsAtOnce)
        for (int target = 0; target < rows; ++target)
        {
            auto* const change = changes.data() + static_cast<ASizeT>(target) * width;
            for (auto index = Zero<ASizeT>(); index < kernelCount; ++index)
            {
                const auto& kernel = kernels[index];
                const auto reach = static_cast<int>(kernel.getReach());
                const auto scattered = kernel.scattered();
                const auto& own = sources[static_cast<ASizeT>(target)];
                const auto& ownStarts = starts[static_cast<ASizeT>(target)];
                for (auto source = ownStarts[index]; source < ownStarts[index + 1]; ++source)
                {
                    change[own[source].column] -= own[source].light * scattered;
                }
                const auto from = std::max(target - reach, 0);
                const auto to = std::min(target + reach, rows - 1);
                for (auto sourceRow = from; sourceRow <= to; ++sourceRow)
                {
                    const auto& taps = kernel.row(target - sourceRow);
                    const auto tapCount = taps.columns.size();
                    if (tapCount == Zero<ASizeT>())
                    {
                        continue;
                    }
                    const auto& ofRow = sources[static_cast<ASizeT>(sourceRow)];
                    const auto& rowStarts = starts[static_cast<ASizeT>(sourceRow)];
                    for (auto at = rowStarts[index]; at < rowStarts[index + 1]; ++at)
                    {
                        const auto& source = ofRow[at];
                        const auto middle = static_cast<int>(source.column);
                        for (auto tap = Zero<ASizeT>(); tap < tapCount; ++tap)
                        {
                            // (what would leave the image is lost)
                            if (const auto column = middle + taps.columns[tap]; column >= 0 && column <= lastColumn)
                            {
                                change[column] = multiplyAdd(taps.weights[tap], source.light, change[column]);
                            }
                        }
                    }
                }
            }
        }

        // into the image, and into its spectra
        const auto signal = spectra ? spectra->getSignal() : SpectralImage().getSignal();
        const auto toRGB = color::XYZToSRGBLinear();
#pragma omp parallel for schedule(dynamic, RowsAtOnce)
        for (int index = 0; index < rows; ++index)
        {
            const auto first = static_cast<ASizeT>(index) * width;
            for (auto pixel = first; pixel < first + width; ++pixel)
            {
                const auto& change = changes[pixel];
                if (!anyTrue(change != Zero<Float8>()))
                {
                    continue;
                }
                if (spectra)
                {
                    (*spectra)[pixel] += change;
                    image[pixel] += zeroW(signal.displayOf(spectral::Spectrum{change}).value);
                }
                else
                {
                    image[pixel] += zeroW(toRGB * lowerHalf(change));
                }
            }
        }
        return {count, kernels.front().getReach()};
    }
}
