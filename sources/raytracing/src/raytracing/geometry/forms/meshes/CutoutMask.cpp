#include "raytracing/geometry/forms/meshes/CutoutMask.h"
#include "../../../../stdafx.h"

#include "raytracing/common/HDRImage.h"
#include "raytracing/geometry/forms/meshes/BilinearTexels.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

namespace raytracer
{
    CutoutMask::CutoutMask(
        const ASizeT width, const ASizeT height, std::vector<UInt_8> opacitiesIn, const Float threshold
    )
        : texelsAcross(vectorization::sqrt(static_cast<Float>(width) * static_cast<Float>(height))),
          limit(threshold * static_cast<Float>(255)), imageSize(width * height), opacities(std::move(opacitiesIn))
    {
        assert(width > 0 && height > 0 && opacities.size() == width * height);

        // the levels' shares, by an image's means of the texels as the threshold decides them
        HDRImage covered(Size2(width, height));
        for (auto i = Zero<ASizeT>(); i < imageSize; ++i)
        {
            covered[i] = static_cast<Float>(opacities[i]) < limit ? Zero<Float4>() : One<Float4>();
        }
        covered.buildMipLevels();
        levels = TexelLevel::chainOf(covered);
        for (auto level = One<ASizeT>(); level < levels.size(); ++level)
        {
            const auto size = covered.getMipResolution(level);
            const auto* const shares = covered.getMipData(level);
            for (auto i = Zero<ASizeT>(); i < x(size) * y(size); ++i)
            {
                opacities.push_back(
                    static_cast<UInt_8>(x(shares[i]) * static_cast<Float>(255) + Half<Float>())
                );
            }
        }
        opacities.shrink_to_fit();
    }

    CutoutMask CutoutMask::ofImage(
        const ASizeT width, const ASizeT height, const std::span<const unsigned char> bgra, ImageChannel channel,
        const Float threshold
    )
    {
        assert(bgra.size() == 4 * width * height);
        const auto count = width * height;
        if (channel == ImageChannel::All)
        {
            auto transparent = false;
            for (auto texel = Zero<ASizeT>(); texel < count && !transparent; ++texel)
            {
                transparent = bgra[4 * texel + 3] != 255;
            }
            channel = transparent ? ImageChannel::Alpha : ImageChannel::Luminance;
        }
        std::vector<UInt_8> opacities(count);
        for (auto texel = Zero<ASizeT>(); texel < count; ++texel)
        {
            const auto* const values = &bgra[4 * texel];
            switch (channel)
            {
            case ImageChannel::Red: opacities[texel] = values[2]; break;
            case ImageChannel::Green: opacities[texel] = values[1]; break;
            case ImageChannel::Blue: opacities[texel] = values[0]; break;
            case ImageChannel::Alpha: opacities[texel] = values[3]; break;
            default:
                // Rec. 709's weights in 256ths, of the values as they are encoded
                opacities[texel] = static_cast<UInt_8>((54u * values[2] + 183u * values[1] + 19u * values[0]) >> 8);
                break;
            }
        }
        return CutoutMask(width, height, std::move(opacities), threshold);
    }

    Float4 CutoutMask::texelsOf(const TexelLevel& level, const Int4& indices) const noexcept
    {
        using Lane = Int4::ValueType;
        const auto* const first = &opacities[level.firstTexel];
        // four bytes of a table: there is no gather for them
        return convert<Float4>(Int4(
            static_cast<Lane>(first[static_cast<ASizeT>(x(indices))]),
            static_cast<Lane>(first[static_cast<ASizeT>(y(indices))]),
            static_cast<Lane>(first[static_cast<ASizeT>(z(indices))]),
            static_cast<Lane>(first[static_cast<ASizeT>(w(indices))])
        ));
    }

    bool CutoutMask::covers(const Float4& texCoords) const noexcept
    {
        const auto& image = levels.front();
        const BilinearTexels texels(texCoords, image.resolutionf, image.resolutioni);
        // not "at least the limit": coordinates that are no numbers cut nothing out
        return !(horizontalSum(texelsOf(image, texels.indices) * texels.weights) < limit);
    }

    Float CutoutMask::levelCoverage(const TexelLevel& level, const Float4& texCoords) const noexcept
    {
        const BilinearTexels texels(texCoords, level.resolutionf, level.resolutioni);
        const auto values = texelsOf(level, texels.indices);
        // the image's own texels are opacities: the threshold decides them
        const auto shares = level.firstTexel == Zero<ASizeT>()
                                ? select(values < Float4(limit), Zero<Float4>(), Float4(static_cast<Float>(255)))
                                : values;
        return horizontalSum(shares * texels.weights) / static_cast<Float>(255);
    }

    Float CutoutMask::coverage(const Float4& texCoords, const Float width) const noexcept
    {
        const auto texelsWide = width * texelsAcross;
        // a branch: within a texel, by the opacity's slope there. The edge lies where the opacity reaches the
        // threshold, that far from the point per the slope
        if (!(texelsWide > One<Float>()))
        {
            const auto& image = levels.front();
            const BilinearTexels texels(texCoords, image.resolutionf, image.resolutioni);
            const auto values = texelsOf(image, texels.indices);
            // The slope per texel along u and v, from the texels (x0, y0), (x1, y0), (x0, y1) and (x1, y1): the
            // differences along each row by the row's weights, those between the rows by the columns', and their sums
            // as (u, u, v, v)
            const auto& weights = texels.weights;
            const auto alongRows = (yyww(values) - xxzz(values)) * (weights + yxwz(weights));
            const auto betweenRows = swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::Y, VectorIndices::W>(
                (zwzw(values) - xyxy(values)) * (weights + zwxy(weights))
            );
            const auto slope = xy_xy(alongRows, betweenRows) + zw_zw(alongRows, betweenRows);
            const auto steepness = vectorization::sqrt(Half<Float>() * horizontalSum(slope * slope));
            const auto beyond = horizontalSum(values * weights) - limit;
            const auto reach = max(steepness * texelsWide, std::numeric_limits<Float>::min());
            const auto covered = clamp(beyond / reach + Half<Float>(), Zero<Float>(), One<Float>());
            return beyond == beyond ? covered : One<Float>();
        }
        const auto level = min(std::log2(texelsWide), static_cast<Float>(levels.size() - One<ASizeT>()));
        const auto finer = static_cast<ASizeT>(level);
        const auto share = level - static_cast<Float>(finer);
        const auto fine = levelCoverage(levels[finer], texCoords);
        const auto covered = share > Zero<Float>()
                                 ? mix(fine, levelCoverage(levels[finer + One<ASizeT>()], texCoords), share)
                                 : fine;
        return covered == covered ? covered : One<Float>();
    }

    Float CutoutMask::coverageWithin(const Float4& minimum, const Float4& maximum) const noexcept
    {
        // the level whose texels are at least as wide as the rectangle: the four around its middle reach over it
        const auto extents = (maximum - minimum) * levels.front().resolutionf;
        const auto across = max(x(extents), y(extents));
        const auto last = levels.size() - One<ASizeT>();
        const auto level = across > One<Float>()
                               ? static_cast<ASizeT>(min(std::ceil(std::log2(across)), static_cast<Float>(last)))
                               : Zero<ASizeT>();
        return levelCoverage(levels[level], Half<Float4>() * (minimum + maximum));
    }

    bool CutoutMask::cutsAnything() const noexcept
    {
        return std::ranges::any_of(std::span(opacities).first(imageSize), [this](const UInt_8 opacity)
        {
            return static_cast<Float>(opacity) < limit;
        });
    }
}
