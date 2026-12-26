#include "raytracing/shading/weigh_facets_by_image.h"
#include "../../stdafx.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/FacetEmitter.h"
#include "raytracing/shading/FacetTreeEmitter.h"
#include "raytracing/shading/LightInfo.h"

#include <variant>
#include <vector>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;

        // The blocks of 8 points per facet: all for the few facets of a facet emitter; of a tree's many, a facet whose
        // first 8 points differ (the image varies on it: a large facet, an edge in the image) takes them all, an even
        // one (most of a fine mesh's) the first block
        constexpr ASizeT PointBlocks = 8;

        // by how much of their mean the first block's values may differ for an even facet
        constexpr auto EvenSpread = static_cast<Float>(0.05);

        // The image's mean factor on a facet: at points spread evenly over it (Roberts' R2 sequence, the square root
        // of one variable for equal areas), moved out by the depth of the surface that the facets stand for
        [[nodiscard]] Float meanFactor(
            const LightInfo& light, const LightSurface& surface, const FacetEmitter::Facet& facet, const Float depth,
            const bool stopsWhereEven
        ) noexcept
        {
            alignas(YMM_ALIGNMENT) static constexpr auto Indices = floatArray({0.5, 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5});
            const auto normal = Float3x8(convert<Float3>(facet.normal));
            const auto corner = Float3x8(convert<Float3>(facet.corner + facet.normal * Float4(depth)));
            const auto firstEdge = Float3x8(convert<Float3>(facet.firstEdge));
            const auto secondEdge = Float3x8(convert<Float3>(facet.secondEdge));
            auto sum = Zero<Float8>();
            auto blocks = Zero<ASizeT>();
            while (blocks < PointBlocks)
            {
                const auto block = blocks++;
                const auto indices = Float8(Indices.data()) + Float8(static_cast<Float>(block * Lanes));
                const auto alongX = indices * Float8(static_cast<Float>(0.7548776662466927));
                const auto alongY = indices * Float8(static_cast<Float>(0.5698402909980532));
                const auto roots = sqrt(alongX - floor(alongX));
                const auto alongSecond = roots * (alongY - floor(alongY));
                const auto points =
                    multiplyAdd(secondEdge, alongSecond, multiplyAdd(firstEdge, roots - alongSecond, corner));
                const auto peaks = surface.factorsAt(light, points, normal).peaks;
                sum += peaks;
                if (stopsWhereEven && block == Zero<ASizeT>() && !(max(peaks) - min(peaks) > EvenSpread * horizontalSum(peaks) / Lanes))
                {
                    break;
                }
            }
            return horizontalSum(sum) / static_cast<Float>(blocks * Lanes);
        }
    }

    bool weighFacetsByImage(LightInfo& light, const LightSurface& surface, const Float minContrast)
    {
        if (!light.form)
        {
            return false;
        }
        auto* const facets = std::get_if<FacetEmitter>(&light.form->emitter);
        auto* const tree = std::get_if<FacetTreeEmitter>(&light.form->emitter);
        if (!facets && !tree)
        {
            return false;
        }
        const auto count = facets ? facets->facets.size() : tree->facetPlaces();
        const auto clear = [&]
        {
            if (facets)
            {
                facets->weigh({});
            }
            else
            {
                tree->weigh({});
            }
        };
        clear();
        // (a falloff alone is about the same on every facet)
        if (!surface.getImage(0))
        {
            return false;
        }

        // each facet's mean factor, and their mean and their squares' mean over the facets' area
        std::vector<Float> factors(count, One<Float>());
        auto area = 0.0;
        auto mean = 0.0;
        auto squares = 0.0;
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            const auto facet = facets ? facets->facets[index] : tree->facetAt(index);
            if (!(facet.area > Zero<Float>()))
            {
                continue;
            }
            factors[index] = meanFactor(light, surface, facet, facets ? facets->depth : tree->depth, !facets);
            area += static_cast<double>(facet.area);
            mean += static_cast<double>(facet.area) * static_cast<double>(factors[index]);
            squares += static_cast<double>(facet.area) * static_cast<double>(factors[index])
                * static_cast<double>(factors[index]);
        }
        if (!(mean > 0.0) || !(squares * area >= static_cast<double>(minContrast) * mean * mean))
        {
            return false;
        }
        const auto perMean = static_cast<Float>(area / mean);
        for (auto& factor : factors)
        {
            factor = Half<Float>() * multiplyAdd(factor, perMean, One<Float>());
        }
        if (facets)
        {
            facets->weigh(factors);
        }
        else
        {
            tree->weigh(factors);
        }
        return true;
    }
}
