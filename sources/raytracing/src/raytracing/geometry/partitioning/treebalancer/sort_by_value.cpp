#include "raytracing/geometry/partitioning/treebalancer/sort_by_value.h"
#include "../../../../stdafx.h"

#include <algorithm>
#include <array>
#include <limits>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT DigitBits = 11;
        constexpr ASizeT Digits = ASizeT{1} << DigitBits;
        constexpr ASizeT Passes = (std::numeric_limits<IndexedValue::Key>::digits + DigitBits - 1) / DigitBits;

        // fewer values than a digit has sort faster by comparisons
        constexpr ASizeT RadixSortSize = 512;

        [[nodiscard]] ASizeT digitOf(const IndexedValue& value, const ASizeT pass) noexcept
        {
            return static_cast<ASizeT>(value.key >> (pass * DigitBits)) & (Digits - 1);
        }
    }

    void sortByValue(std::vector<IndexedValue>& values)
    {
        if (values.size() < RadixSortSize)
        {
            std::stable_sort(values.begin(), values.end(), [](const IndexedValue& a, const IndexedValue& b)
            {
                return a.key < b.key;
            });
            return;
        }

        // least significant digit first
        std::array<std::array<std::uint32_t, Digits>, Passes> counts{};
        for (const auto& value : values)
        {
            for (auto pass = Zero<ASizeT>(); pass < Passes; ++pass)
            {
                ++counts[pass][digitOf(value, pass)];
            }
        }
        std::vector<IndexedValue> sorted(values.size());
        for (auto pass = Zero<ASizeT>(); pass < Passes; ++pass)
        {
            auto& offsets = counts[pass];
            if (offsets[digitOf(values.front(), pass)] == values.size())
            {
                // all values share this digit
                continue;
            }
            auto offset = Zero<std::uint32_t>();
            for (auto& count : offsets)
            {
                offset += std::exchange(count, offset);
            }
            for (const auto& value : values)
            {
                sorted[offsets[digitOf(value, pass)]++] = value;
            }
            values.swap(sorted);
        }
    }
}
