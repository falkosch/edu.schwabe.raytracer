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

        // The least half side of a box cut around objects: around a single upright disc it would have none
        constexpr auto MinCutExtent = static_cast<Float>(1e-4);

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

        // The box around the corners and the margin, turned about the y axis as it has the least area seen from above:
        // along one of the sides of their hull
        void boxAround(const std::vector<Float4>& corners, const Float margin, FormOperandModel& boxOut)
        {
            std::vector<Float2> points;
            auto lowest = Infinity<Float>();
            auto highest = NegativeInfinity<Float>();
            for (const auto& corner : corners)
            {
                points.emplace_back(x(corner), z(corner));
                lowest = min(lowest, y(corner));
                highest = max(highest, y(corner));
            }
            const auto outline = hull(points);
            auto least = Infinity<Float>();
            auto along = OneX<Float2>();
            auto low = Float2();
            auto high = Float2();
            // the first corner's side last: of equal ones the turn of 0 where the box stands along the axes
            for (auto side = Zero<ASizeT>(); side <= outline.size(); ++side)
            {
                auto direction = OneX<Float2>();
                if (side > Zero<ASizeT>())
                {
                    direction = outline[side % outline.size()] - outline[side - One<ASizeT>()];
                    const auto length = vectorization::length(direction);
                    if (!(length > Zero<Float>()))
                    {
                        continue;
                    }
                    direction = direction / Float2(length);
                }
                const auto across = Float2(-y(direction), x(direction));
                auto sideLow = Float2(Infinity<Float>());
                auto sideHigh = Float2(NegativeInfinity<Float>());
                for (const auto& point : points)
                {
                    const auto at = Float2(dot(point, direction), dot(point, across));
                    sideLow = min(sideLow, at);
                    sideHigh = max(sideHigh, at);
                }
                const auto sides = sideHigh - sideLow;
                // (a side that saves nothing but rounding doesn't turn it)
                if (const auto area = x(sides) * y(sides); area < least * static_cast<Float>(0.9999))
                {
                    least = area;
                    along = direction;
                    low = sideLow;
                    high = sideHigh;
                }
            }
            const auto across = Float2(-y(along), x(along));
            const auto middle = Half<Float2>() * (low + high);
            const auto center = Float2(x(middle)) * along + Float2(y(middle)) * across;
            const auto half = Half<Float2>() * (high - low) + Float2(margin);
            boxOut.form = FormModel{};
            boxOut.form.kind = FormKind::Box;
            boxOut.count = {1, 1, 1};
            boxOut.placement = PlacementModel{};
            boxOut.placement.translation = Float3(x(center), Half<Float>() * (lowest + highest), y(center));
            boxOut.placement.scale = max(
                Float3(x(half), Half<Float>() * (highest - lowest) + margin, y(half)), Float3(MinCutExtent)
            );
            // (z runs to the front, a turn about y from z to x)
            boxOut.placement.rotation = Float3(
                Zero<Float>(),
                static_cast<Float>(-180.0 / std::numbers::pi)
                    * static_cast<Float>(std::atan2(static_cast<double>(y(along)), static_cast<double>(x(along)))),
                Zero<Float>()
            );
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

    UInt_32 quickCoarseness(const LandscapeModel& model) noexcept
    {
        constexpr auto MostCells = 128;
        const auto cells = std::clamp(model.resolution, 1, LandscapeModel::MaxResolution);
        return static_cast<UInt_32>((cells + MostCells - 1) / MostCells);
    }

    std::vector<FormOperandModel> landscapeCuts(const LandscapeModel& model, const FootprintLookup& footprints)
    {
        std::vector<FormOperandModel> cuts;
        for (const auto& cut : model.cuts)
        {
            if (cut.shape == CutShape::Solid)
            {
                cuts.push_back(cut.solid);
                continue;
            }
            std::vector<Float4> corners;
            for (const auto& name : footprints ? cut.objects : std::vector<std::string>{})
            {
                const auto footprint = footprints(name);
                corners.insert(corners.end(), footprint.corners.begin(), footprint.corners.end());
            }
            if (!corners.empty())
            {
                auto box = cut.solid;
                boxAround(corners, cut.margin, box);
                cuts.push_back(std::move(box));
            }
        }
        return cuts;
    }
}
