#include "raytracing/shading/lens/smooth_blurred_guides.h"
#include "../../../stdafx.h"

#include "raytracing/common/HDRImage.h"

#include <algorithm>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // The least blur whose guides are smoothed, and the share of its radius that they are smoothed over
        constexpr auto MinBlur = static_cast<Float>(2);
        const auto RadiusShare = Half<Float>();

        // The most pixels to each side
        constexpr int MaxRadius = 8;

        // Rows per piece of work
        constexpr int RowsAtOnce = 4;
    }

    void smoothBlurredGuides(HDRImage& guides, HDRImage& albedos, const std::vector<Float>& blurs)
    {
        const auto resolution = guides.getResolution();
        const auto width = static_cast<int>(x(resolution));
        const auto height = static_cast<int>(y(resolution));
        const auto count = static_cast<ASizeT>(width) * static_cast<ASizeT>(height);
        if (blurs.size() != count || count == Zero<ASizeT>())
        {
            return;
        }
        // (the sums as they were: every pixel reads its neighbours')
        const std::vector<Float4, AlignedAllocator<Float4>> guideSums(guides.getData(), guides.getData() + count);
        const std::vector<Float4, AlignedAllocator<Float4>> albedoSums(albedos.getData(), albedos.getData() + count);
#pragma omp parallel for schedule(dynamic, RowsAtOnce)
        for (int row = 0; row < height; ++row)
        {
            for (int column = 0; column < width; ++column)
            {
                const auto index = static_cast<ASizeT>(row) * static_cast<ASizeT>(width) + static_cast<ASizeT>(column);
                const auto blur = blurs[index];
                // (a blur that is no number stays too)
                if (!(blur >= MinBlur))
                {
                    continue;
                }
                const auto reach = std::min(blur * Half<Float>() * RadiusShare, static_cast<Float>(MaxRadius));
                const auto radius = static_cast<int>(std::ceil(reach));
                const auto squaredReach = reach * reach;
                const auto least = blur * Half<Float>();
                auto guide = Zero<Float4>();
                auto albedo = Zero<Float4>();
                const auto lastRow = std::min(row + radius, height - 1);
                const auto lastColumn = std::min(column + radius, width - 1);
                for (auto y = std::max(row - radius, 0); y <= lastRow; ++y)
                {
                    const auto first = static_cast<ASizeT>(y) * static_cast<ASizeT>(width);
                    const auto dy = static_cast<Float>(y - row);
                    for (auto x = std::max(column - radius, 0); x <= lastColumn; ++x)
                    {
                        const auto dx = static_cast<Float>(x - column);
                        const auto tap = first + static_cast<ASizeT>(x);
                        if (dx * dx + dy * dy <= squaredReach && blurs[tap] >= least)
                        {
                            guide += guideSums[tap];
                            albedo += albedoSums[tap];
                        }
                    }
                }
                guides[index] = guide;
                albedos[index] = albedo;
            }
        }
    }
}
