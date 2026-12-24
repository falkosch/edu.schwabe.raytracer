#include "raytracing/geometry/forms/meshes/NormalMap.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/BilinearTexels.h"

#include <cassert>

namespace raytracer
{
    NormalMap::NormalMap(
        const ASizeT width, const ASizeT height, std::vector<unsigned char> bgra, const Float strength
    )
        : texels(std::move(bgra))
    {
        using Lane = Int4::ValueType;
        assert(width > 0 && height > 0 && texels.size() == 4 * width * height);
        const auto w = static_cast<Lane>(width);
        const auto h = static_cast<Lane>(height);
        resolutioni = Int4(w, h, w, h);
        resolutionf = convert<Float4>(resolutioni);
        const auto strengths = Float4(strength, strength, One<Float>(), Zero<Float>());
        scale = strengths * Float4(Two<Float>() / static_cast<Float>(255));
        offset = -strengths;
    }

    Float4 NormalMap::sample(const Float4& texCoords) const noexcept
    {
        using Lane = Int4::ValueType;
        const BilinearTexels around(texCoords, resolutionf, resolutioni);
        // a texel's red, green and blue: bytes of a table, there is no gather for them
        const auto texel = [this](const Lane index)
        {
            const auto* const values = &texels[4 * static_cast<ASizeT>(index)];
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

        const auto mapped = sample(texCoords);
        const auto bent =
            normalize3(tangent * xxxx(mapped) + bitangent * yyyy(mapped) + normal * zzzz(mapped));
        // on the facet's side the smooth normal is on (not for a bent one that is no number either)
        return select(dot3v(bent, flatNormal) * dot3v(normal, flatNormal) > Zero<Float4>(), bent, normal);
    }
}
