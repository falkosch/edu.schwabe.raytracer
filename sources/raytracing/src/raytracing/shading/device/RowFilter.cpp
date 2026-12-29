#include "raytracing/shading/device/RowFilter.h"
#include "../../../stdafx.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numeric>

namespace raytracer
{
    RowFilter::RowFilter(const ASizeT tapsIn, const ASizeT targets)
        : taps(tapsIn), sources(tapsIn * targets), weights(tapsIn * targets, Zero<Float>())
    {
    }

    void RowFilter::set(
        const ASizeT target, const ASizeT tap, const std::ptrdiff_t source, const ASizeT rows, const Float weight
    ) noexcept
    {
        const auto index = target * taps + tap;
        const auto last = static_cast<std::ptrdiff_t>(rows) - One<std::ptrdiff_t>();
        sources[index] = static_cast<ASizeT>(std::clamp(source, Zero<std::ptrdiff_t>(), last));
        weights[index] = weight;
    }

    RowFilter RowFilter::blur(const ASizeT rows, const Float deviation)
    {
        assert(deviation > Zero<Float>());
        // (what lies further out is a five hundredth)
        const auto reach = static_cast<std::ptrdiff_t>(std::ceil(static_cast<Float>(3) * deviation));
        const auto taps = static_cast<ASizeT>(2 * reach + 1);
        std::vector<Float> shape(taps);
        for (auto tap = Zero<ASizeT>(); tap < taps; ++tap)
        {
            const auto distance = static_cast<Float>(static_cast<std::ptrdiff_t>(tap) - reach) / deviation;
            shape[tap] = std::exp(-Half<Float>() * distance * distance);
        }
        const auto sum = std::accumulate(shape.begin(), shape.end(), Zero<Float>());
        RowFilter filter(taps, rows);
        for (auto row = Zero<ASizeT>(); row < rows; ++row)
        {
            for (auto tap = Zero<ASizeT>(); tap < taps; ++tap)
            {
                const auto source = static_cast<std::ptrdiff_t>(row + tap) - reach;
                filter.set(row, tap, source, rows, shape[tap] / sum);
            }
        }
        return filter;
    }

    RowFilter RowFilter::average(const ASizeT rows, const ASizeT fewer)
    {
        assert(fewer > Zero<ASizeT>() && fewer <= rows);
        const auto each = static_cast<Float>(rows) / static_cast<Float>(fewer);
        const auto taps = static_cast<ASizeT>(std::ceil(each)) + One<ASizeT>();
        RowFilter filter(taps, fewer);
        for (auto row = Zero<ASizeT>(); row < fewer; ++row)
        {
            const auto begin = static_cast<Float>(row) * each;
            const auto end = begin + each;
            const auto first = static_cast<std::ptrdiff_t>(begin);
            for (auto tap = Zero<ASizeT>(); tap < taps; ++tap)
            {
                const auto source = first + static_cast<std::ptrdiff_t>(tap);
                const auto from = std::max(begin, static_cast<Float>(source));
                const auto to = std::min(end, static_cast<Float>(source + One<std::ptrdiff_t>()));
                filter.set(row, tap, source, rows, std::max(to - from, Zero<Float>()) / each);
            }
        }
        return filter;
    }

    RowFilter RowFilter::interpolate(const ASizeT rows, const ASizeT more)
    {
        constexpr ASizeT Taps = 2;
        RowFilter filter(Taps, more);
        const auto each = static_cast<Float>(rows) / static_cast<Float>(more);
        for (auto row = Zero<ASizeT>(); row < more; ++row)
        {
            const auto place = (static_cast<Float>(row) + Half<Float>()) * each - Half<Float>();
            const auto before = std::floor(place);
            const auto source = static_cast<std::ptrdiff_t>(before);
            const auto after = place - before;
            filter.set(row, Zero<ASizeT>(), source, rows, One<Float>() - after);
            filter.set(row, One<ASizeT>(), source + One<std::ptrdiff_t>(), rows, after);
        }
        return filter;
    }

    SignalPlane RowFilter::operator()(const SignalPlane& plane) const
    {
        const auto targets = weights.size() / taps;
        SignalPlane filtered(plane.getWidth(), targets);
        const auto rows = static_cast<int>(targets);
#pragma omp parallel for
        for (int index = 0; index < rows; ++index)
        {
            const auto target = static_cast<ASizeT>(index);
            auto* const row = filtered.row(target);
            for (auto tap = target * taps; tap < (target + One<ASizeT>()) * taps; ++tap)
            {
                const auto* const source = plane.row(sources[tap]);
                const auto weight = Float8(weights[tap]);
                for (auto block = Zero<ASizeT>(); block < plane.getBlocks(); ++block)
                {
                    row[block] = multiplyAdd(source[block], weight, row[block]);
                }
            }
        }
        return filtered;
    }
}
