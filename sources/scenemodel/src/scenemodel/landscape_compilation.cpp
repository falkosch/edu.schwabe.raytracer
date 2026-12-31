#include "scenemodel/landscape_compilation.h"
#include "../stdafx.h"

#include "scenemodel/orientation_of.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <ranges>

namespace scenemodel
{
    using raytracer::LandscapeParameters;
    using raytracer::LevelClearing;

    namespace
    {
        // A disc's corners
        constexpr int DiscCorners = 64;

        [[nodiscard]] std::vector<Float2> rectangleOutline(const ClearingModel& model)
        {
            const auto turned = orientationOf(Float3(Zero<Float>(), model.rotation, Zero<Float>()));
            const auto half = Half<Float2>() * model.size;
            std::vector<Float2> outline;
            for (const auto& corner : {
                     -half, half * Float2(One<Float>(), NegativeOne<Float>()), half,
                     half * Float2(NegativeOne<Float>(), One<Float>())
                 })
            {
                const auto at = turned * Float4(x(corner), Zero<Float>(), y(corner), Zero<Float>());
                outline.push_back(model.position + Float2(x(at), z(at)));
            }
            return outline;
        }

        [[nodiscard]] std::vector<Float2> discOutline(const ClearingModel& model)
        {
            // around the disc, not within it
            const auto radius = static_cast<double>(model.radius) / std::cos(std::numbers::pi / DiscCorners);
            std::vector<Float2> outline;
            for (auto corner = 0; corner < DiscCorners; ++corner)
            {
                const auto angle = 2.0 * std::numbers::pi * corner / DiscCorners;
                outline.push_back(
                    model.position + Float2(
                        static_cast<Float>(radius * std::cos(angle)), static_cast<Float>(radius * std::sin(angle))
                    )
                );
            }
            return outline;
        }

        // Twice the area of the triangle, above 0 where it turns left
        [[nodiscard]] Float turn(const Float2& a, const Float2& b, const Float2& c) noexcept
        {
            const auto products = (b - a) * yx(c - a);
            return x(products) - y(products);
        }

        // The convex outline around the points (Andrew's monotone chain): the lower side, then the upper one back
        [[nodiscard]] std::vector<Float2> hull(std::vector<Float2> points)
        {
            std::ranges::sort(points, [](const Float2& a, const Float2& b)
            {
                return x(a) < x(b) || (x(a) == x(b) && y(a) < y(b));
            });
            std::vector<Float2> outline;
            const auto addSide = [&outline](const auto& side)
            {
                const auto first = outline.size();
                for (const auto& point : side)
                {
                    while (outline.size() >= first + Two<ASizeT>()
                        && !(turn(outline[outline.size() - Two<ASizeT>()], outline.back(), point) > Zero<Float>()))
                    {
                        outline.pop_back();
                    }
                    outline.push_back(point);
                }
                // the other side begins there
                outline.pop_back();
            };
            addSide(points);
            addSide(std::views::reverse(points));
            return outline;
        }

        // Sets the clearing's outline, and its height where the model gives none
        void clearObjects(const ClearingModel& model, const FootprintLookup& footprints, LevelClearing& clearing)
        {
            std::vector<Float2> points;
            std::optional<Float> lowest;
            for (const auto& name : model.objects)
            {
                const auto footprint = footprints(name);
                for (const auto& corner : footprint.corners)
                {
                    points.emplace_back(x(corner), z(corner));
                }
                if (footprint.lowest)
                {
                    lowest = min(lowest.value_or(*footprint.lowest), *footprint.lowest);
                }
            }
            if (points.empty())
            {
                return;
            }
            clearing.outline = hull(std::move(points));
            clearing.height = model.height ? model.height : lowest;
        }
    }

    LandscapeParameters compileLandscape(const LandscapeModel& model, const FootprintLookup& footprints)
    {
        LandscapeParameters parameters;
        parameters.seed = static_cast<UInt_32>(model.seed);
        parameters.size = model.size;
        parameters.height = model.height;
        parameters.featureSize = model.featureSize;
        parameters.roughness = model.roughness;
        parameters.ridges = model.ridges;
        parameters.warp = model.warp;
        parameters.edge = model.edge;
        parameters.erosion = model.erosion;
        parameters.steepest = model.steepest;
        parameters.depth = model.depth;
        parameters.resolution =
            static_cast<UInt_32>(std::clamp(model.resolution, 1, LandscapeModel::MaxResolution));
        for (const auto& clearing : model.clearings)
        {
            LevelClearing compiled;
            compiled.margin = clearing.margin;
            compiled.blend = clearing.blend;
            compiled.height = clearing.height;
            switch (clearing.shape)
            {
            case ClearingShape::Rectangle:
                compiled.outline = rectangleOutline(clearing);
                break;
            case ClearingShape::Disc:
                compiled.outline = discOutline(clearing);
                break;
            case ClearingShape::Outline:
                compiled.outline = clearing.points;
                break;
            case ClearingShape::Objects:
                if (footprints)
                {
                    clearObjects(clearing, footprints, compiled);
                }
                break;
            }
            parameters.clearings.push_back(std::move(compiled));
        }
        return parameters;
    }
}
