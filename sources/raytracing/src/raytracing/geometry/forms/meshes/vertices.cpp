#include "raytracing/geometry/forms/meshes/vertices.h"
#include "../../../../stdafx.h"

#include <limits>

namespace raytracer
{
    AxisAlignedBoundingBox computeBounding(const std::vector<Float4>& vertices) noexcept
    {
        auto allBounding = AxisAlignedBoundingBox();

#pragma omp parallel
        {
            auto bounding = AxisAlignedBoundingBox();

#pragma omp for
            for (auto i = int{0}; i < static_cast<int>(vertices.size()); i++)
            {
                bounding = extendBy(bounding, vertices[static_cast<ASizeT>(i)]);
            }

#pragma omp critical
            {
                allBounding = extendBy(allBounding, bounding);
            }
        }

        return allBounding;
    }

    AxisAlignedBoundingBox computeStandardMesh(std::vector<Float4>& vertices) noexcept
    {
        const auto bounds = computeBounding(vertices);
        const auto translation = center(bounds);
        const auto verticesExtents = extents(bounds);
        const auto smallest =
            min3v(blendMasked(verticesExtents, max3v(verticesExtents), verticesExtents == Zero<Float4>()));
        // vertices all at one point have no extent (nor a reciprocal of it): their facets, without area, go later
        const auto scale =
            select(smallest >= Float4(std::numeric_limits<Float>::min()), reciprocal(smallest), One<Float4>());

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(vertices.size()); i++)
        {
            const auto index = static_cast<ASizeT>(i);
            vertices[index] = replaceW((vertices[index] - translation) * scale, One<Float>());
        }

        return computeBounding(vertices);
    }
}
