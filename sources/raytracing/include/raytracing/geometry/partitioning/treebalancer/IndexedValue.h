#pragma once

#include <vectorization.h>

#include <cstdint>
#include <type_traits>

namespace raytracer
{
    using namespace vectorization;

    // An index with the value it is sorted by (sortByValue)
    struct IndexedValue
    {
        using Key = std::conditional_t<sizeof(Float) == sizeof(std::uint32_t), std::uint32_t, std::uint64_t>;

        // the value's bits as an unsigned integer that compares like the value (-0 like 0)
        Key key;

        std::uint32_t index;

        IndexedValue() = default;

        IndexedValue(Float value, ASizeT index) noexcept;
    };
}
