#include "raytracing/common/FootprintLookups.h"
#include "../../stdafx.h"

#include <cmath>

namespace raytracer
{
    FootprintLookups::FootprintLookups(
        const Float4& texCoords, const Float4& footprint, const Float4& resolution, const ASizeT levels
    ) noexcept
    {
        // Both diameters in texels, (u1, v1, u2, v2). Farther than FarthestReach images a footprint is the whole
        // image's mean anyway: the bound keeps the squares finite.
        constexpr auto FarthestReach = static_cast<Float>(1e4);
        const auto diameters = clamp(footprint, Float4(-FarthestReach), Float4(FarthestReach)) * resolution;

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
        minified = levels > Zero<ASizeT>() && longerSquared > One<Float>();
        if (!minified)
        {
            return;
        }
        const auto longer = vectorization::sqrt(longerSquared);
        const auto shorter = vectorization::sqrt(max(mean - root, Zero<Float>()));

        // the width that one lookup covers, at least a texel, and how many of them fill the longer axis (one more only
        // from a share of a lookup on, so that round footprints take one)
        constexpr auto Share = static_cast<Float>(0.05);
        const auto width = max(max(shorter, longer / MaxAnisotropy), One<Float>());
        const auto lookups = max(vectorization::ceil(longer / width - Share), One<Float>());
        count = static_cast<ASizeT>(lookups);

        // the step from one to the next along the longer axis, the eigenvector of the larger eigenvalue (the longer of
        // its two forms, the other may be 0)
        step = Zero<Float4>();
        if (lookups > One<Float>())
        {
            const auto direction = skew >= Zero<Float>()
                                       ? Float4(root + skew, uv, Zero<Float>(), Zero<Float>())
                                       : Float4(uv, root - skew, Zero<Float>(), Zero<Float>());
            step = direction * Float4(longer / (lookups * length3(direction))) / resolution;
        }
        first = texCoords - step * Float4(Half<Float>() * (lookups - One<Float>()));

        // the two levels around it: level k's texels are 2^k wide
        const auto level = min(std::log2(width), static_cast<Float>(levels));
        finer = static_cast<ASizeT>(level);
        coarserShare = level - static_cast<Float>(finer);
    }
}
