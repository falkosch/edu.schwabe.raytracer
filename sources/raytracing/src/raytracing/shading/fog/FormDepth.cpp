#include "raytracing/shading/fog/FormDepth.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/Form.h"
#include "raytracing/shading/fog/FogForm.h"
#include "raytracing/shading/fog/FogSpans.h"
#include "raytracing/shading/fog/FogVolume.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace raytracer
{
    namespace
    {
        constexpr auto Resolution = FormDepth::Resolution;
        constexpr auto RowBlocks = Resolution / Float8::SIZE;

        // How far apart the points lie that hand on their nearest surface points, pass by pass: the surface is known
        // along all three lines through a point, so half the table isn't far
        constexpr std::array<int, 6> Steps{16, 8, 4, 2, 1, 1};

        // Where no surface is known: far away, its square a number
        constexpr auto Nowhere = static_cast<Float>(1e15);

        // values in blocks of 8
        using Values = std::vector<Float8, AlignedAllocator<Float8>>;

        [[nodiscard]] Float& valueAt(Values& values, const ASizeT index) noexcept
        {
            return values[index / Float8::SIZE][index % Float8::SIZE];
        }

        // The nearest known surface point of each of the table's points
        struct NearestPoints
        {
            std::array<Values, 3> axes;

            NearestPoints()
            {
                axes.fill(Values(Resolution * Resolution * RowBlocks, Float8(Nowhere)));
            }

            [[nodiscard]] Float3x8 gather(const Int8& indices) const noexcept
            {
                const auto along = [&](const Values& values)
                {
                    return vectorization::gather(&values.front()[Zero<ASizeT>()], indices);
                };
                return Float3x8(along(axes[0]), along(axes[1]), along(axes[2]));
            }
        };

        // All the points where the table's lines cross the surface
        class SurfacePoints
        {
        public:
            void add(const Float4& point)
            {
                if (count % Float8::SIZE == Zero<ASizeT>())
                {
                    blocks.emplace_back(Float8(Nowhere), Float8(Nowhere), Float8(Nowhere));
                }
                auto& block = blocks.back();
                const auto lane = count % Float8::SIZE;
                block.soaX[lane] = x(point);
                block.soaY[lane] = y(point);
                block.soaZ[lane] = z(point);
                ++count;
            }

            [[nodiscard]] Float distanceTo(const Float4& point) const noexcept
            {
                const auto from = Float3x8(convert<Float3>(point));
                auto squared = Float8(std::numeric_limits<Float>::max());
                for (const auto& block : blocks)
                {
                    squared = min(squared, dot(block - from, block - from));
                }
                return std::sqrt(min(squared));
            }

        private:
            std::vector<Float3x8, AlignedAllocator<Float3x8>> blocks;
            ASizeT count{};
        };

        // A row's places along x, in lanes
        [[nodiscard]] Float8 placesAlong(const ASizeT first, const Float start, const Float step) noexcept
        {
            return multiplyAdd(
                Float8(static_cast<Float>(first)) + Float8(0, 1, 2, 3, 4, 5, 6, 7), Float8(step), Float8(start)
            );
        }
    }

    FormDepth::FormDepth(const std::shared_ptr<const Form>& form) : depths(Resolution * Resolution * RowBlocks)
    {
        // a cell more than the form's box to one side and two to the other: its middle, often the deepest point, is one
        // of the table's
        const auto bounding = form->getBounding();
        const auto steps = zeroW(extents(bounding) / Float4(static_cast<Float>(Resolution - 4)));
        const auto start = oneW(bounding.minimum - steps);
        const std::array<Float, 3> starts{x(start), y(start), z(start)};
        const std::array<Float, 3> stepsOf{x(steps), y(steps), z(steps)};
        origin = Float3x8(convert<Float3>(start));
        pointsPerLength = Float3x8(convert<Float3>(One<Float4>() / oneW(steps)));

        // where the lines through the points cross the surface, and which points lie inside
        NearestPoints nearest;
        Values signs(depths.size(), NegativeOne<Float8>());
        FogVolume place;
        place.shape = FogShape::Form;
        place.form = form;
        place.center = OneW<Float4>();
        const FogForm placed(place);
        SurfacePoints surfacePoints;
        constexpr std::array<ASizeT, 3> Strides{1, Resolution, Resolution * Resolution};
        for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
        {
            const auto second = (axis + 1) % 3;
            const auto third = (axis + 2) % 3;
            // (the lines of a plane of the third axis share no block with another's along x and y, those along z do:
            // one thread takes them all)
            for (auto line = Zero<ASizeT>(); line < Resolution * Resolution; ++line)
            {
                const auto across = line % Resolution;
                const auto along = line / Resolution;
                auto from = start;
                from[second] = starts[second] + static_cast<Float>(across) * stepsOf[second];
                from[third] = starts[third] + static_cast<Float>(along) * stepsOf[third];
                auto direction = Zero<Float4>();
                direction[axis] = One<Float>();
                FogSpans spans;
                placed.cross(Ray(from, direction), static_cast<Float>(Resolution) * stepsOf[axis], spans);
                if (spans.count == Zero<ASizeT>())
                {
                    continue;
                }
                for (auto part = Zero<ASizeT>(); part < spans.count; ++part)
                {
                    surfacePoints.add(from + direction * Float4(spans.fromOf(part)));
                    surfacePoints.add(from + direction * Float4(spans.toOf(part)));
                }
                const auto base = across * Strides[second] + along * Strides[third];
                auto span = Zero<ASizeT>();
                for (auto point = Zero<ASizeT>(); point < Resolution; ++point)
                {
                    const auto distance = static_cast<Float>(point) * stepsOf[axis];
                    while (span + One<ASizeT>() < spans.count && distance >= spans.fromOf(span + One<ASizeT>()))
                    {
                        ++span;
                    }
                    // the bounds of the part it lies in or after, and the next part's beginning
                    auto best = spans.fromOf(span);
                    const auto take = [&](const Float bound)
                    {
                        best = std::abs(bound - distance) < std::abs(best - distance) ? bound : best;
                    };
                    take(spans.toOf(span));
                    if (span + One<ASizeT>() < spans.count)
                    {
                        take(spans.fromOf(span + One<ASizeT>()));
                    }
                    const auto index = base + point * Strides[axis];
                    if (axis == Zero<ASizeT>() && distance >= spans.fromOf(span) && distance <= spans.toOf(span))
                    {
                        valueAt(signs, index) = One<Float>();
                    }
                    const auto known = valueAt(nearest.axes[0], index) < Nowhere
                        ? length3(
                              Float4(
                                  valueAt(nearest.axes[0], index), valueAt(nearest.axes[1], index),
                                  valueAt(nearest.axes[2], index), Zero<Float>()
                              )
                              - zeroW(from + direction * Float4(distance))
                          )
                        : Nowhere;
                    if (std::abs(best - distance) < known)
                    {
                        const auto surface = from + direction * Float4(best);
                        valueAt(nearest.axes[0], index) = x(surface);
                        valueAt(nearest.axes[1], index) = y(surface);
                        valueAt(nearest.axes[2], index) = z(surface);
                    }
                }
            }
        }

        // each point takes the nearest of what its neighbours know, farther and nearer ones in turn
        auto next = nearest;
        for (const auto step : Steps)
        {
#pragma omp parallel for schedule(static)
            for (auto row = 0; row < static_cast<int>(Resolution * Resolution); ++row)
            {
                const auto rowY = row % static_cast<int>(Resolution);
                const auto rowZ = row / static_cast<int>(Resolution);
                const auto pointY = Float8(starts[1] + static_cast<Float>(rowY) * stepsOf[1]);
                const auto pointZ = Float8(starts[2] + static_cast<Float>(rowZ) * stepsOf[2]);
                for (auto block = Zero<ASizeT>(); block < RowBlocks; ++block)
                {
                    const auto first = static_cast<Int>(block * Float8::SIZE);
                    const auto columns = Int8(first) + Int8(0, 1, 2, 3, 4, 5, 6, 7);
                    const auto points =
                        Float3x8(placesAlong(static_cast<ASizeT>(first), starts[0], stepsOf[0]), pointY, pointZ);
                    const auto own = static_cast<ASizeT>(row) * RowBlocks + block;
                    auto best =
                        Float3x8(nearest.axes[0][own], nearest.axes[1][own], nearest.axes[2][own]);
                    auto bestSquared = dot(best - points, best - points);
                    constexpr auto most = static_cast<int>(Resolution) - 1;
                    for (auto dz = -step; dz <= step; dz += step)
                    {
                        const auto otherZ = std::clamp(rowZ + dz, 0, most);
                        for (auto dy = -step; dy <= step; dy += step)
                        {
                            const auto otherY = std::clamp(rowY + dy, 0, most);
                            const auto otherRow = Int8(static_cast<Int>((otherZ * (most + 1) + otherY) * (most + 1)));
                            for (auto dx = -step; dx <= step; dx += step)
                            {
                                const auto others = min(
                                    max(columns + Int8(static_cast<Int>(dx)), Zero<Int8>()),
                                    Int8(static_cast<Int>(most))
                                );
                                const auto candidate = nearest.gather(otherRow + others);
                                const auto squared = dot(candidate - points, candidate - points);
                                const auto nearer = squared < bestSquared;
                                best = select(nearer, candidate, best);
                                bestSquared = select(nearer, squared, bestSquared);
                            }
                        }
                    }
                    next.axes[0][own] = best.soaX;
                    next.axes[1][own] = best.soaY;
                    next.axes[2][own] = best.soaZ;
                    depths[own] = vectorization::sqrt(bestSquared) * signs[own];
                }
            }
            std::swap(nearest, next);
        }

        // Per the deepest: near the table's deepest point, which may lie half a cell beside it (in a thin tube a tenth
        // of its depth)
        auto deepest = Zero<ASizeT>();
        for (auto index = Zero<ASizeT>(); index < depths.size() * Float8::SIZE; ++index)
        {
            deepest = valueAt(depths, index) > valueAt(depths, deepest) ? index : deepest;
        }
        auto deepestPoint = start
            + steps * Float4(
                  static_cast<Float>(deepest % Resolution), static_cast<Float>(deepest / Resolution % Resolution),
                  static_cast<Float>(deepest / (Resolution * Resolution)), Zero<Float>()
              );
        auto deepestDepth = surfacePoints.distanceTo(deepestPoint);
        auto reach = steps * Float4(Half<Float>());
        for (auto halving = 0; halving < 5; ++halving)
        {
            const auto around = deepestPoint;
            for (auto corner = 0; corner < 27; ++corner)
            {
                const auto candidate = around
                    + reach * Float4(
                          static_cast<Float>(corner % 3 - 1), static_cast<Float>(corner / 3 % 3 - 1),
                          static_cast<Float>(corner / 9 - 1), Zero<Float>()
                      );
                const auto distance = surfacePoints.distanceTo(candidate);
                if (distance > deepestDepth)
                {
                    deepestDepth = distance;
                    deepestPoint = candidate;
                }
            }
            reach = reach * Float4(Half<Float>());
        }
        const auto scale = Float8(One<Float>() / std::max(deepestDepth, std::numeric_limits<Float>::min()));
        for (auto& block : depths)
        {
            block *= scale;
        }
    }

    Float8 FormDepth::at(const Float3x8& points) const noexcept
    {
        // between the 8 points of the table around each
        const auto last = Float8(static_cast<Float>(Resolution - 1));
        const auto placeOf = [&last](const Float8& offsets, const Float8& perLength)
        {
            return min(max(offsets * perLength, Zero<Float8>()), last);
        };
        const auto offsets = points - origin;
        const auto placesX = placeOf(offsets.soaX, pointsPerLength.soaX);
        const auto placesY = placeOf(offsets.soaY, pointsPerLength.soaY);
        const auto placesZ = placeOf(offsets.soaZ, pointsPerLength.soaZ);
        const auto lastCell = last - One<Float8>();
        const auto cellsX = min(floor(placesX), lastCell);
        const auto cellsY = min(floor(placesY), lastCell);
        const auto cellsZ = min(floor(placesZ), lastCell);
        const auto withinX = placesX - cellsX;
        const auto withinY = placesY - cellsY;
        const auto withinZ = placesZ - cellsZ;
        const auto perRow = Float8(static_cast<Float>(Resolution));
        // (whole numbers below 2^24: exact)
        const auto cells = convert<Int8>(multiplyAdd(multiplyAdd(cellsZ, perRow, cellsY), perRow, cellsX));
        const auto* const values = &depths.front()[Zero<ASizeT>()];
        const auto alongRow = [&](const ASizeT offset)
        {
            const auto low = gather(values + offset, cells);
            return multiplyAdd(gather(values + offset + One<ASizeT>(), cells) - low, withinX, low);
        };
        const auto across = [&](const ASizeT offset)
        {
            const auto low = alongRow(offset);
            return multiplyAdd(alongRow(offset + Resolution) - low, withinY, low);
        };
        const auto low = across(Zero<ASizeT>());
        return multiplyAdd(across(Resolution * Resolution) - low, withinZ, low);
    }
}
