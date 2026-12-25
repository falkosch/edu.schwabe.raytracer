#include "raytracing/common/HDRImage.h"
#include "../../stdafx.h"

#include "raytracing/common/load_exr.h"
#include "raytracing/common/load_radiance_hdr.h"
#include "raytracing/common/save_exr.h"
#include "raytracing/common/save_radiance_hdr.h"
#include "raytracing/shading/color/primaries.h"
#include "raytracing/shading/color/view_transform.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <logging.h>
#include <vector>

#ifndef MSVC
#include <memory>
#endif

static const auto Log = logging::scope("HDRImage");

namespace raytracer
{
    namespace
    {
        // PFM stores IEEE float32; the writer and the little-endian detection rely on the native float format
        using PFMValueType = float;
        static_assert(sizeof(PFMValueType) == sizeof(std::uint32_t));
        static_assert(std::endian::native == std::endian::little);

        constexpr ASizeT PFMColorChannels = 3;
    }

    HDRImage::HDRImage() : resolution(One<ASizeT>())
    {
        init();
    }

    HDRImage::HDRImage(const Size2& resolutionIn) : resolution(resolutionIn)
    {
        init();
    }

    HDRImage::HDRImage(const Bitmap& bitmap, const bool srgbColorConversion)
        : resolution(bitmap.getResolution())
    {
        using BitmapValueType = Bitmap::VectorType::ValueType;
        using BitmapValueLimits = std::numeric_limits<BitmapValueType>;
        using ImageValueType = VectorType::ValueType;

        init();
        constexpr BitmapValueType MIN = BitmapValueLimits::lowest();
        constexpr BitmapValueType MAX = BitmapValueLimits::max();
        const ImageValueType W = convert<ImageValueType>(MAX);
        const ImageValueType OFFSET = -convert<ImageValueType>(MIN);
        const ImageValueType RSCALE = reciprocal(W + OFFSET);
        const ASizeT width = x(resolution), stride = bitmap.getStride();
        const int heighti = static_cast<int>(y(resolution));

#pragma omp parallel for
        for (int yi = Zero<int>(); yi < heighti; ++yi)
        {
            const auto y = static_cast<ASizeT>(yi);
            const ASizeT scanlineIn = y * stride;
            const ASizeT scanlineOut = y * width;

            for (ASizeT x = Zero<ASizeT>(); x < width; ++x)
            {
                // the bitmap stores b,g,r
                const ASizeT indexIn = scanlineIn + x * Bitmap::VectorType::SIZE;
                const auto texel =
                    Int4(bitmap[indexIn + Two<ASizeT>()], bitmap[indexIn + One<ASizeT>()],
                         bitmap[indexIn + Zero<ASizeT>()]);
                const auto normalized = zeroW(convert<Float4>(texel) + OFFSET) * RSCALE;
                data[scanlineOut + x] = srgbColorConversion
                                            ? color::srgbDecode(normalized)
                                            : normalized;
            }
        }
    }

    HDRImage::~HDRImage() = default;

    HDRImage::VectorType* HDRImage::getData() noexcept
    {
        return data.get();
    }

    const HDRImage::VectorType* HDRImage::getData() const noexcept
    {
        return data.get();
    }

    HDRImage::VectorType& HDRImage::operator[](const ASizeT index) noexcept
    {
        return data[index];
    }

    const HDRImage::VectorType& HDRImage::operator[](const ASizeT index) const noexcept
    {
        return data[index];
    }

    const Size2 HDRImage::getResolution() const noexcept
    {
        return resolution;
    }

    void HDRImage::minMax(
        VectorType& min, VectorType& max, SelectorFunction minSelector, SelectorFunction maxSelector
    ) const noexcept
    {
        const int count = static_cast<int>(x(resolution) * y(resolution));

#pragma omp parallel
        {
            VectorType pmin = min, pmax = max;

#pragma omp for nowait
            for (int i = Zero<int>(); i < count; ++i)
            {
                const VectorType v = data[i];
                pmin = minSelector(pmin, v);
                pmax = maxSelector(pmax, v);
            }
#pragma omp critical
            {
                min = minSelector(min, pmin);
                max = maxSelector(max, pmax);
            }
        }
    }

    void HDRImage::compressChannels() noexcept
    {
        struct Selectors
        {
            static VectorType min(const VectorType& a, const VectorType& b)
            {
                return select(length3(a) <= length3(b), a, b);
            }

            static VectorType max(const VectorType& a, const VectorType& b)
            {
                return select(length3(a) >= length3(b), a, b);
            }
        };

        auto Imin = VectorType(std::numeric_limits<VectorType::ValueType>::max());
        auto Imax = VectorType(); // zero
        minMax(Imin, Imax, &Selectors::min, &Selectors::max);

        // find scaling of the image from range [0, |Imax|] to [0, 1]
        const VectorType::ValueType epsilon = reciprocal(static_cast<VectorType::ValueType>(256));
        VectorType::ValueType maxLength = length3(Imax);
        const VectorType::ValueType f = reciprocal(maxLength);
        maxLength = max(maxLength, epsilon);

        // find base of logarithmic scaling
        const VectorType::ValueType minLength = max(length3(Imin), epsilon);
        const auto base = VectorType(maxLength / minLength);

        // compress the image with a logarithmic model
        const int count = static_cast<int>(x(resolution) * y(resolution));

#pragma omp parallel for
        for (int i = Zero<int>(); i < count; ++i)
        {
            // apply the logarithmic scaling
            data[i] = pow(base, data[i] * f) * minLength;
        }
    }

    void HDRImage::normalizeEachChannel() noexcept
    {
        struct Selectors
        {
            static VectorType min(const VectorType& a, const VectorType& b)
            {
                return vectorization::min(a, b);
            }

            static VectorType max(const VectorType& a, const VectorType& b)
            {
                return vectorization::max(a, b);
            }
        };

        auto min = VectorType(std::numeric_limits<VectorType::ValueType>::max());
        auto max = VectorType(std::numeric_limits<VectorType::ValueType>::lowest());
        const int count = static_cast<int>(x(resolution) * y(resolution));
        minMax(min, max, &Selectors::min, &Selectors::max);

        // recalculate min and max in order to favor a fma-apply over the image in the last step
        max = reciprocal(max - min);
        // A channel whose range is so wide that its scale is subnormal maps to 0 (the depth map's fourth, which is no
        // depth: a missed ray's reach as it is, 3.4e38). Scaled as it is, every pixel's product is subnormal and takes
        // a microcode assist: 2.3 ms for the two maps of a 512 x 512 preview on 32 threads, 0.3 ms without
        // (.backlog/DONE/rendering-frame-output-costs.md)
        const auto smallestNormal = VectorType(std::numeric_limits<VectorType::ValueType>::min());
        max = select(abs(max) >= smallestNormal, max, Zero<VectorType>());
        min *= -max;

        // the last step, apply a scaling of the image from range [min, max] to [0, 1]
#pragma omp parallel for
        for (int i = Zero<int>(); i < count; ++i)
        {
            const auto ii = static_cast<ASizeT>(i);
            data[ii] = multiplyAdd(max, data[ii], min);
        }
    }

    HDRImage::Level::Level() noexcept : texels()
    {
    }

    HDRImage::Level::Level(const Size2& resolutionIn, const VectorType* const texelsIn) noexcept
        : resolution(resolutionIn), resolutionf(xyxy(convert<Float4>(resolution))),
          resolutioni(convert<Int4>(resolutionf)), lastTexelf(resolutionf - One<Float4>()),
          lastTexeli(resolutioni - One<Int4>()), texels(texelsIn)
    {
    }

    void HDRImage::init()
    {
        const auto size = x(resolution) * y(resolution);
        data = std::make_unique<VectorType[]>(size);
        baseLevel = Level(resolution, data.get());
    }

    Float4 HDRImage::Level::sampleBilinear(const Float4& texCoords, const TextureWrap wrap) const noexcept
    {
        using Lane = Int4::ValueType;

        // the lanes (u, v, u, v) that are clamped instead of wrapped around, from TextureWrap's bits (1: u, 2: v)
        const Int4 axisBits(One<Lane>(), Two<Lane>(), One<Lane>(), Two<Lane>());
        const Int4 clampedLanes = (Int4(static_cast<Lane>(wrap)) & axisBits) != Zero<Int4>();

        // bi-linear weights between the texel centers; clamped lanes stay between the centers of the edge texels
        // (wrapping would blend v = 1 with the bottom row)
        const Float4 position = texCoords * resolutionf - Half<Float4>();
        const Float4 uv = select(clampedLanes, clamp(position, Zero<Float4>(), lastTexelf), position % resolutionf);
        const Float4 cell = floor(uv);
        const Float4 partialArea = uv - cell;

        // column and row of the texel and of its successor. A wrapped lane at the resolution (the successor of the
        // last texel, or rounding in the modulo) goes back to 0. The clamp keeps a clamped lane's successor at the
        // last texel and every index within the image, also for NaN coordinates (converted to the lowest integer).
        const Int4 corners =
            xyxy(convert<Int4>(cell)) + Int4(Zero<Lane>(), Zero<Lane>(), One<Lane>(), One<Lane>());
        const Int4 wraps = (corners >= resolutioni) & ~clampedLanes & resolutioni;
        const Int4 texel = clamp(corners - wraps, Zero<Int4>(), lastTexeli);

        // the indices of (x0, y0), (x1, y0), (x0, y1) and (x1, y1)
        const Int4 rows = swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::W, VectorIndices::W>(texel);
        const Int4 columns = swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::X, VectorIndices::Z>(texel);
        const Int4 indices = rows * xxxx(resolutioni) + columns;

        return mix(
            mix(texels[static_cast<ASizeT>(x(indices))], texels[static_cast<ASizeT>(y(indices))], xxxx(partialArea)),
            mix(texels[static_cast<ASizeT>(z(indices))], texels[static_cast<ASizeT>(w(indices))], xxxx(partialArea)),
            yyyy(partialArea)
        );
    }

    Float4 HDRImage::sampleBilinear(const Float4& texCoords, const TextureWrap wrap) const noexcept
    {
        return baseLevel.sampleBilinear(texCoords, wrap);
    }

    namespace
    {
        // The texels of a level along one axis that a texel of the next level covers: the first one, how many, and the
        // share of the texel that each fills
        struct CoveredTexels
        {
            ASizeT first;
            ASizeT count;
            Float4 shares[3];
        };

        // Of a size of 2 n texels each covers 2, of 2 n + 1 texels 2 + 1 / n: the middle one whole, those beside it in
        // part. A size of 1 stays.
        [[nodiscard]] std::vector<CoveredTexels> coveredTexels(const ASizeT size, const ASizeT halved)
        {
            auto covered = std::vector<CoveredTexels>(halved);
            const auto perSize = One<Float>() / static_cast<Float>(size);
            for (auto i = Zero<ASizeT>(); i < halved; ++i)
            {
                if (size == One<ASizeT>())
                {
                    covered[i] = {Zero<ASizeT>(), One<ASizeT>(), {One<Float4>()}};
                }
                else if (size % Two<ASizeT>() == Zero<ASizeT>())
                {
                    covered[i] = {Two<ASizeT>() * i, Two<ASizeT>(), {Half<Float4>(), Half<Float4>()}};
                }
                else
                {
                    covered[i] = {
                        Two<ASizeT>() * i, 3,
                        {
                            Float4(static_cast<Float>(halved - i) * perSize),
                            Float4(static_cast<Float>(halved) * perSize),
                            Float4(static_cast<Float>(i + One<ASizeT>()) * perSize)
                        }
                    };
                }
            }
            return covered;
        }
    }

    void HDRImage::buildMipLevels()
    {
        if (!mipLevels.empty())
        {
            return;
        }
        const auto halved = [](const Size2& size)
        {
            return max(size / Two<Size2>(), One<Size2>());
        };
        const auto isLast = [](const Size2& size)
        {
            return x(size) * y(size) <= One<ASizeT>();
        };
        auto count = Zero<ASizeT>();
        for (auto size = resolution; !isLast(size);)
        {
            size = halved(size);
            count += x(size) * y(size);
        }
        mipTexels = std::make_unique<VectorType[]>(count);

        const VectorType* source = data.get();
        auto* target = mipTexels.get();
        for (auto size = resolution; !isLast(size);)
        {
            const auto next = halved(size);
            const auto width = x(size);
            const auto nextWidth = x(next);
            const auto columns = coveredTexels(width, nextWidth);
            const auto rows = coveredTexels(y(size), y(next));
            const auto height = static_cast<int>(y(next));
#pragma omp parallel for
            for (int yi = Zero<int>(); yi < height; ++yi)
            {
                const auto& row = rows[static_cast<ASizeT>(yi)];
                auto* const line = target + static_cast<ASizeT>(yi) * nextWidth;
                for (auto xi = Zero<ASizeT>(); xi < nextWidth; ++xi)
                {
                    const auto& column = columns[xi];
                    auto sum = Zero<VectorType>();
                    for (auto j = Zero<ASizeT>(); j < row.count; ++j)
                    {
                        const auto* const texels = source + (row.first + j) * width + column.first;
                        auto along = Zero<VectorType>();
                        for (auto i = Zero<ASizeT>(); i < column.count; ++i)
                        {
                            along = multiplyAdd(texels[i], column.shares[i], along);
                        }
                        sum = multiplyAdd(along, row.shares[j], sum);
                    }
                    line[xi] = sum;
                }
            }
            mipLevels.emplace_back(next, target);
            source = target;
            target += nextWidth * y(next);
            size = next;
        }
    }

    ASizeT HDRImage::getMipLevelCount() const noexcept
    {
        return mipLevels.size();
    }

    Size2 HDRImage::getMipResolution(const ASizeT level) const noexcept
    {
        return level == Zero<ASizeT>() ? resolution : mipLevels[level - One<ASizeT>()].resolution;
    }

    const HDRImage::VectorType* HDRImage::getMipData(const ASizeT level) const noexcept
    {
        return level == Zero<ASizeT>() ? data.get() : mipLevels[level - One<ASizeT>()].texels;
    }

    Float4
    HDRImage::sampleFiltered(const Float4& texCoords, const Float4& footprint, const TextureWrap wrap) const noexcept
    {
        // Both diameters in texels, (u1, v1, u2, v2). Farther than FarthestReach images a footprint is the whole
        // image's mean anyway: the bound keeps the squares finite.
        constexpr auto FarthestReach = static_cast<Float>(1e4);
        const auto diameters =
            clamp(footprint, Float4(-FarthestReach), Float4(FarthestReach)) * baseLevel.resolutionf;

        // The ellipse's own axes: with the diameters as the columns of J, the squares of their lengths are the
        // eigenvalues of J J^T = ((uu, uv), (uv, vv)), the mean of uu and vv plus and minus root
        const auto squares = diameters * diameters;
        const auto diagonal = squares + zwxy(squares);
        const auto products = diameters * yxwz(diameters);
        const auto uv = x(products) + z(products);
        const auto mean = Half<Float>() * (x(diagonal) + y(diagonal));
        const auto skew = Half<Float>() * (x(diagonal) - y(diagonal));
        const auto root = vectorization::sqrt(skew * skew + uv * uv);
        const auto longerSquared = mean + root;
        // a branch, not a select: magnified and as it is, no level below the image counts (nor for no number)
        if (mipLevels.empty() || !(longerSquared > One<Float>()))
        {
            return baseLevel.sampleBilinear(texCoords, wrap);
        }
        const auto longer = vectorization::sqrt(longerSquared);
        const auto shorter = vectorization::sqrt(max(mean - root, Zero<Float>()));

        // the width that one lookup covers, at least a texel, and how many of them fill the longer axis (one more only
        // from a share of a lookup on, so that round footprints take one)
        constexpr auto Share = static_cast<Float>(0.05);
        const auto width = max(max(shorter, longer / MaxAnisotropy), One<Float>());
        const auto lookups = max(vectorization::ceil(longer / width - Share), One<Float>());

        // the step from one to the next along the longer axis, the eigenvector of the larger eigenvalue (the longer of
        // its two forms, the other may be 0)
        auto step = Zero<Float4>();
        if (lookups > One<Float>())
        {
            const auto direction = skew >= Zero<Float>()
                                       ? Float4(root + skew, uv, Zero<Float>(), Zero<Float>())
                                       : Float4(uv, root - skew, Zero<Float>(), Zero<Float>());
            step = direction * Float4(longer / (lookups * length3(direction))) / baseLevel.resolutionf;
        }
        auto coordinates = texCoords - step * Float4(Half<Float>() * (lookups - One<Float>()));

        // the two levels around it: level k's texels are 2^k wide
        const auto level = min(std::log2(width), static_cast<Float>(mipLevels.size()));
        const auto finer = static_cast<ASizeT>(level);
        const auto share = level - static_cast<Float>(finer);
        const auto& fine = finer == Zero<ASizeT>() ? baseLevel : mipLevels[finer - One<ASizeT>()];
        const auto* const coarse = share > Zero<Float>() ? &mipLevels[finer] : nullptr;
        auto fineSum = Zero<Float4>();
        auto coarseSum = Zero<Float4>();
        const auto count = static_cast<ASizeT>(lookups);
        for (auto i = Zero<ASizeT>(); i < count; ++i)
        {
            fineSum += fine.sampleBilinear(coordinates, wrap);
            if (coarse)
            {
                coarseSum += coarse->sampleBilinear(coordinates, wrap);
            }
            coordinates += step;
        }
        const auto sum = coarse ? mix(fineSum, coarseSum, Float4(share)) : fineSum;
        return sum / Float4(lookups);
    }

    bool HDRImage::saveAsPFM(const std::string& filename) const
    {
        std::ofstream file(filename.c_str(), std::ios::binary | std::ios::trunc);
        if (!file.is_open())
        {
            Log.error([fn = filename] { return "opening file " + fn + " failed"; });
            return false;
        }

        // a negative scale marks little-endian data
        const auto width = x(resolution);
        const auto height = y(resolution);
        file << "PF\n" << width << ' ' << height << "\n-1.0\n";

        std::vector<PFMValueType> scanline(PFMColorChannels * width);
        for (auto row = Zero<ASizeT>(); row < height; ++row)
        {
            for (auto column = Zero<ASizeT>(); column < width; ++column)
            {
                const auto& texel = data[row * width + column];
                auto* const values = &scanline[PFMColorChannels * column];
                values[0] = static_cast<PFMValueType>(x(texel));
                values[1] = static_cast<PFMValueType>(y(texel));
                values[2] = static_cast<PFMValueType>(z(texel));
            }
            file.write(
                reinterpret_cast<const char*>(scanline.data()),
                static_cast<std::streamsize>(scanline.size() * sizeof(PFMValueType))
            );
        }

        file.flush();
        file.close();
        return file.good();
    }

    std::unique_ptr<HDRImage> HDRImage::loadPFM(const std::string& filename)
    {
        std::ifstream file(filename.c_str(), std::ios::binary);
        if (!file.is_open())
        {
            Log.error([fn = filename] { return "opening file " + fn + " failed"; });
            return nullptr;
        }

        // the header: magic, width, height and scale separated by whitespace, then a single whitespace character
        std::string magic;
        auto width = Zero<ASizeT>();
        auto height = Zero<ASizeT>();
        auto scale = Zero<double>();
        file >> magic >> width >> height >> scale;
        file.get();
        if (!file || (magic != "PF" && magic != "Pf") || width == Zero<ASizeT>() || height == Zero<ASizeT>()
            || scale == Zero<double>())
        {
            Log.error([fn = filename] { return "File " + fn + " is not a PFM file"; });
            return nullptr;
        }

        const auto channels = magic == "PF" ? PFMColorChannels : One<ASizeT>();
        // a positive scale marks big-endian data
        const auto byteSwapped = scale > Zero<double>();
        auto loaded = std::make_unique<HDRImage>(Size2(width, height));

        std::vector<std::uint32_t> scanline(channels * width);
        const auto value = [&scanline, byteSwapped](const ASizeT index)
        {
            const auto bits = byteSwapped ? std::byteswap(scanline[index]) : scanline[index];
            return static_cast<Float>(std::bit_cast<PFMValueType>(bits));
        };
        for (auto row = Zero<ASizeT>(); row < height; ++row)
        {
            file.read(
                reinterpret_cast<char*>(scanline.data()),
                static_cast<std::streamsize>(scanline.size() * sizeof(std::uint32_t))
            );
            if (!file)
            {
                Log.error([fn = filename] { return "File " + fn + " is truncated"; });
                return nullptr;
            }
            for (auto column = Zero<ASizeT>(); column < width; ++column)
            {
                const auto index = channels * column;
                loaded->data[row * width + column] = channels == PFMColorChannels
                    ? Float4(value(index), value(index + One<ASizeT>()), value(index + Two<ASizeT>()), Zero<Float>())
                    : zeroW(Float4(value(index)));
            }
        }

        Log.info([fn = filename, width, height]
        {
            return "Image " + fn + "; " + std::to_string(width) + "x" + std::to_string(height) + " loaded.";
        });
        return loaded;
    }

    bool HDRImage::saveAsHDR(const std::string& filename) const
    {
        return saveRadianceHDR(*this, filename);
    }

    std::unique_ptr<HDRImage> HDRImage::loadHDR(const std::string& filename)
    {
        return loadRadianceHDR(filename);
    }

    bool HDRImage::saveAsEXR(const std::string& filename, const EXRPixelType pixelType) const
    {
        return saveEXR(*this, filename, pixelType);
    }

    std::unique_ptr<HDRImage> HDRImage::loadEXR(const std::string& filename)
    {
        // the free function, not this one
        return raytracer::loadEXR(filename);
    }
}
