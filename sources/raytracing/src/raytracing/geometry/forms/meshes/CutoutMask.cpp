#include "raytracing/geometry/forms/meshes/CutoutMask.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/BilinearTexels.h"

#include <algorithm>
#include <cassert>

namespace raytracer
{
    CutoutMask::CutoutMask(
        const ASizeT width, const ASizeT height, std::vector<UInt_8> opacitiesIn, const Float threshold
    )
        : limit(threshold * static_cast<Float>(255)), opacities(std::move(opacitiesIn))
    {
        using Lane = Int4::ValueType;
        assert(width > 0 && height > 0 && opacities.size() == width * height);
        const auto w = static_cast<Lane>(width);
        const auto h = static_cast<Lane>(height);
        resolutioni = Int4(w, h, w, h);
        resolutionf = convert<Float4>(resolutioni);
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

    bool CutoutMask::covers(const Float4& texCoords) const noexcept
    {
        using Lane = Int4::ValueType;
        const BilinearTexels texels(texCoords, resolutionf, resolutioni);
        const auto& at = texels.indices;
        // four bytes of a table: there is no gather for them
        const Int4 values(
            static_cast<Lane>(opacities[static_cast<ASizeT>(x(at))]),
            static_cast<Lane>(opacities[static_cast<ASizeT>(y(at))]),
            static_cast<Lane>(opacities[static_cast<ASizeT>(z(at))]),
            static_cast<Lane>(opacities[static_cast<ASizeT>(w(at))])
        );
        // not "at least the limit": coordinates that are no numbers cut nothing out
        return !(horizontalSum(convert<Float4>(values) * texels.weights) < limit);
    }

    bool CutoutMask::cutsAnything() const noexcept
    {
        return std::ranges::any_of(opacities, [this](const UInt_8 opacity)
        {
            return static_cast<Float>(opacity) < limit;
        });
    }
}
