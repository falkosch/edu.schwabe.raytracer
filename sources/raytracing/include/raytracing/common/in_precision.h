#pragma once

#include <vectorization.h>

#include <type_traits>

namespace raytracer
{
    using namespace vectorization;

    // A vector in another precision (a table's or a fit's double, the API's), or as it is
    template <typename To, typename From>
    [[nodiscard]] To inPrecision(const From& v) noexcept
    {
        if constexpr (std::is_same_v<To, From>)
        {
            return v;
        }
        else
        {
            return convert<To>(v);
        }
    }
}
