#include "raytracing/geometry/forms/meshes/NormalMap.h"
#include "../../../../stdafx.h"

#include "raytracing/common/FootprintLookups.h"
#include "raytracing/common/HDRImage.h"
#include "raytracing/geometry/forms/meshes/BilinearTexels.h"

#include <cassert>

namespace raytracer
{
    NormalMap::NormalMap(
        const ASizeT width, const ASizeT height, std::vector<unsigned char> bgra, const Float strength
    )
        : texels(std::move(bgra))
    {
        assert(width > 0 && height > 0 && texels.size() == 4 * width * height);
        const auto strengths = Float4(strength, strength, One<Float>(), Zero<Float>());
        scale = strengths * Float4(Two<Float>() / static_cast<Float>(255));
        offset = -strengths;

        // the levels' means, by an image's of the bytes
        HDRImage values(Size2(width, height));
        for (auto i = Zero<ASizeT>(); i < width * height; ++i)
        {
            const auto* const bytes = &texels[4 * i];
            values[i] = convert<Float4>(
                Int4(static_cast<Int4::ValueType>(bytes[0]), static_cast<Int4::ValueType>(bytes[1]),
                     static_cast<Int4::ValueType>(bytes[2]), static_cast<Int4::ValueType>(bytes[3]))
            );
        }
        values.buildMipLevels();
        levels = TexelLevel::chainOf(values);
        for (auto level = One<ASizeT>(); level < levels.size(); ++level)
        {
            const auto size = values.getMipResolution(level);
            const auto* const means = values.getMipData(level);
            for (auto i = Zero<ASizeT>(); i < x(size) * y(size); ++i)
            {
                const auto rounded = convert<Int4>(floor(means[i] + Half<Float4>()));
                texels.push_back(static_cast<unsigned char>(x(rounded)));
                texels.push_back(static_cast<unsigned char>(y(rounded)));
                texels.push_back(static_cast<unsigned char>(z(rounded)));
                texels.push_back(static_cast<unsigned char>(w(rounded)));
            }
        }
        texels.shrink_to_fit();
    }

    Float4 NormalMap::sample(const Float4& texCoords) const noexcept
    {
        return sampleLevel(levels.front(), texCoords);
    }

    Float4 NormalMap::sampleFiltered(const Float4& texCoords, const Float4& footprint) const noexcept
    {
        const FootprintLookups lookups(
            texCoords, Half<Float4>() * footprint, levels.front().resolutionf, levels.size() - One<ASizeT>()
        );
        if (!lookups.minified)
        {
            return Zero<Float4>();
        }
        const auto& fine = levels[lookups.finer];
        const auto* const coarse =
            lookups.coarserShare > Zero<Float>() ? &levels[lookups.finer + One<ASizeT>()] : nullptr;
        auto coordinates = lookups.first;
        auto fineSum = Zero<Float4>();
        auto coarseSum = Zero<Float4>();
        for (auto i = Zero<ASizeT>(); i < lookups.count; ++i)
        {
            fineSum += sampleLevel(fine, coordinates);
            if (coarse)
            {
                coarseSum += sampleLevel(*coarse, coordinates);
            }
            coordinates += lookups.step;
        }
        const auto sum = coarse ? mix(fineSum, coarseSum, Float4(lookups.coarserShare)) : fineSum;
        return blend<false, false, false, true>(sum / Float4(static_cast<Float>(lookups.count)), One<Float4>());
    }

    Float4 NormalMap::sampleLevel(const TexelLevel& level, const Float4& texCoords) const noexcept
    {
        using Lane = Int4::ValueType;
        const BilinearTexels around(texCoords, level.resolutionf, level.resolutioni);
        const auto* const first = &texels[4 * level.firstTexel];
        // a texel's red, green and blue: bytes of a table, there is no gather for them
        const auto texel = [first](const Lane index)
        {
            const auto* const values = first + 4 * static_cast<ASizeT>(index);
            return convert<Float4>(
                Int4(static_cast<Lane>(values[2]), static_cast<Lane>(values[1]), static_cast<Lane>(values[0]),
                     Zero<Lane>())
            );
        };
        const auto& at = around.indices;
        const auto& weights = around.weights;
        const auto sum = texel(x(at)) * xxxx(weights) + texel(y(at)) * yyyy(weights)
            + texel(z(at)) * zzzz(weights) + texel(w(at)) * wwww(weights);
        return sum * scale + offset;
    }

    Float4 NormalMap::bend(
        const Float4& normal, const Float4& flatNormal, const Float4& alongU, const Float4& alongV,
        const Float4& texCoords
    ) const noexcept
    {
        return bendBy(sample(texCoords), normal, flatNormal, alongU, alongV);
    }

    Float4 NormalMap::bendBy(
        const Float4& mapped, const Float4& normal, const Float4& flatNormal, const Float4& alongU,
        const Float4& alongV
    ) noexcept
    {
        // the tangent along u, perpendicular to the smooth normal (the lanes of the products are the same)
        const auto offAxis = alongU - normal * dot3v(normal, alongU);
        const auto squared = dot3v(offAxis, offAxis);
        // a branch: nearly every facet's texture coordinates tell the direction
        if (!(x(squared) > Zero<Float>()))
        {
            return normal;
        }
        const auto tangent = offAxis / sqrt(squared);
        // the bitangent on the side on which v grows (mirrored texture coordinates turn it around)
        const auto across = cross3(normal, tangent);
        const auto bitangent = select(dot3v(across, alongV) < Zero<Float4>(), -across, across);

        const auto bent =
            normalize3(tangent * xxxx(mapped) + bitangent * yyyy(mapped) + normal * zzzz(mapped));
        // on the facet's side the smooth normal is on (not for a bent one that is no number either)
        return select(dot3v(bent, flatNormal) * dot3v(normal, flatNormal) > Zero<Float4>(), bent, normal);
    }
}
