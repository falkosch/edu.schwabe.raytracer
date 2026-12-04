#include "raytracing/geometry/partitioning/treebalancer/IndexedValue.h"
#include "../../../../stdafx.h"

#include <bit>
#include <cassert>
#include <limits>

namespace raytracer
{
    namespace
    {
        constexpr auto SignBit = IndexedValue::Key{1} << (std::numeric_limits<IndexedValue::Key>::digits - 1);

        // positive values go above the negative ones, whose order the complement reverses
        [[nodiscard]] IndexedValue::Key keyOf(const Float value) noexcept
        {
            const auto bits = std::bit_cast<IndexedValue::Key>(value);
            if (bits == SignBit)
            {
                return SignBit;
            }
            return (bits & SignBit) != 0 ? ~bits : bits | SignBit;
        }
    }

    IndexedValue::IndexedValue(const Float value, const ASizeT index) noexcept
        : key(keyOf(value)), index(static_cast<std::uint32_t>(index))
    {
        assert(index <= std::numeric_limits<std::uint32_t>::max());
    }
}
