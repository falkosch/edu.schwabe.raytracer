#include "raytracing/shading/device/HaloKernel.h"
#include "../../../stdafx.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>

namespace raytracer
{
    namespace
    {
        // The density at the squares of distances per the farthest
        [[nodiscard]] Float8 densities(const Float8& squares) noexcept
        {
            // (the arc's cosine as an angle: atan2 takes x first)
            const auto distances = sqrt(squares);
            const auto angles = vectorization::atan2(distances, sqrt(max(One<Float8>() - squares, Zero<Float8>())));
            return select(squares < One<Float8>(), angles / (Two<Float8>() * Pi<Float8>() * distances), Zero<Float8>());
        }

        // The 8 values from there on, wherever a block begins (a load without alignment, as the compilers take it)
        [[nodiscard]] Float8 valuesFrom(const Float* const values) noexcept
        {
            Float8 loaded(Uninitialized{});
            std::memcpy(&loaded, values, sizeof(loaded));
            return loaded;
        }

        // The plane with a margin all around that repeats its edge
        [[nodiscard]] SignalPlane withMargin(const SignalPlane& plane, const ASizeT margin)
        {
            SignalPlane wide(plane.getWidth() + margin + margin, plane.getHeight() + margin + margin);
            const auto last = static_cast<int>(plane.getHeight()) - 1;
            const auto rows = static_cast<int>(wide.getHeight());
#pragma omp parallel for
            for (int row = 0; row < rows; ++row)
            {
                const auto from = std::clamp(row - static_cast<int>(margin), 0, last);
                const auto* const source = reinterpret_cast<const Float*>(plane.row(static_cast<ASizeT>(from)));
                auto* const target = reinterpret_cast<Float*>(wide.row(static_cast<ASizeT>(row)));
                const auto width = plane.getWidth();
                std::fill_n(target, margin, source[0]);
                std::copy_n(source, width, target + margin);
                std::fill_n(target + margin + width, margin, source[width - One<ASizeT>()]);
            }
            return wide;
        }
    }

    HaloKernel::HaloKernel(const Float radius)
        : reach(static_cast<ASizeT>(std::ceil(std::max(radius - Half<Float>(), Zero<Float>()))))
    {
        assert(radius >= Zero<Float>());
        // each pixel's mean over 16 x 16 points: the density is steep at its middle and at its edge
        constexpr ASizeT Points = 16;
        const auto side = reach + One<ASizeT>();
        weights.assign(side * side, Zero<Float>());
        if (reach == Zero<ASizeT>())
        {
            weights.front() = One<Float>();
            return;
        }
        constexpr auto Apart = static_cast<Float>(1.0 / Points);
        const auto lanes = (Float8(0, 1, 2, 3, 4, 5, 6, 7) + Half<Float8>()) * Float8(Apart) - Half<Float8>();
        const auto scale = Float8(One<Float>() / (radius * radius));
        auto sum = Zero<Float>();
        for (auto row = Zero<ASizeT>(); row < side; ++row)
        {
            for (auto column = Zero<ASizeT>(); column < side; ++column)
            {
                auto density = Zero<Float8>();
                for (auto point = Zero<ASizeT>(); point < Points; ++point)
                {
                    const auto down = static_cast<Float>(row)
                        + (static_cast<Float>(point) + Half<Float>()) * Apart - Half<Float>();
                    const auto left = Float8(static_cast<Float>(column)) + lanes;
                    const auto right = left + Half<Float8>();
                    const auto below = Float8(down * down);
                    density += densities((left * left + below) * scale) + densities((right * right + below) * scale);
                }
                const auto weight = horizontalSum(density);
                weights[row * side + column] = weight;
                // (it lies in all four quarters, or on the lines between them)
                const auto times = (row == Zero<ASizeT>() ? One<Float>() : Two<Float>())
                    * (column == Zero<ASizeT>() ? One<Float>() : Two<Float>());
                sum += weight * times;
            }
        }
        std::ranges::for_each(weights, [&sum](Float& weight) { weight /= sum; });
    }

    ASizeT HaloKernel::getReach() const noexcept
    {
        return reach;
    }

    Float HaloKernel::weight(const ASizeT columns, const ASizeT rows) const noexcept
    {
        return columns <= reach && rows <= reach ? weights[rows * (reach + One<ASizeT>()) + columns] : Zero<Float>();
    }

    SignalPlane HaloKernel::scatter(const SignalPlane& plane, const Float share) const
    {
        // (a block's loads reach 7 lanes beyond the last pixel's)
        const auto margin = reach + Float8::SIZE;
        const auto wide = withMargin(plane, margin);
        SignalPlane scattered(plane.getWidth(), plane.getHeight());
        const auto rows = static_cast<int>(plane.getHeight());
        const auto kept = Float8(One<Float>() - share);
        const auto side = reach + One<ASizeT>();
#pragma omp parallel for schedule(dynamic, 4)
        for (int index = 0; index < rows; ++index)
        {
            const auto row = static_cast<ASizeT>(index);
            for (auto block = Zero<ASizeT>(); block < plane.getBlocks(); ++block)
            {
                const auto column = margin + block * Float8::SIZE;
                auto sum = Zero<Float8>();
                for (auto down = Zero<ASizeT>(); down < side; ++down)
                {
                    const auto* const above =
                        reinterpret_cast<const Float*>(wide.row(row + margin - down)) + column;
                    const auto* const below =
                        reinterpret_cast<const Float*>(wide.row(row + margin + down)) + column;
                    const auto* const tap = weights.data() + down * side;
                    // (its own row once)
                    const auto both = down == Zero<ASizeT>() ? Half<Float8>() : One<Float8>();
                    auto line = (valuesFrom(above) + valuesFrom(below)) * Float8(tap[0]);
                    for (auto across = One<ASizeT>(); across < side && tap[across] > Zero<Float>(); ++across)
                    {
                        const auto values = valuesFrom(above - across) + valuesFrom(above + across)
                            + valuesFrom(below - across) + valuesFrom(below + across);
                        line = multiplyAdd(values, Float8(tap[across]), line);
                    }
                    sum = multiplyAdd(line, both, sum);
                }
                scattered.row(row)[block] = plane.row(row)[block] * kept + sum * Float8(share);
            }
        }
        return scattered;
    }
}
