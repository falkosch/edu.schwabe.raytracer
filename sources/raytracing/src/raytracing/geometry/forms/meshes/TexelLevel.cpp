#include "raytracing/geometry/forms/meshes/TexelLevel.h"
#include "../../../../stdafx.h"

#include "raytracing/common/HDRImage.h"

namespace raytracer
{
    std::vector<TexelLevel> TexelLevel::chainOf(const HDRImage& image)
    {
        using Lane = Int4::ValueType;
        std::vector<TexelLevel> chain;
        auto firstTexel = Zero<ASizeT>();
        for (auto level = Zero<ASizeT>(); level <= image.getMipLevelCount(); ++level)
        {
            const auto size = image.getMipResolution(level);
            const auto width = static_cast<Lane>(x(size));
            const auto height = static_cast<Lane>(y(size));
            const Int4 resolution(width, height, width, height);
            chain.push_back({convert<Float4>(resolution), resolution, firstTexel});
            firstTexel += x(size) * y(size);
        }
        return chain;
    }
}
