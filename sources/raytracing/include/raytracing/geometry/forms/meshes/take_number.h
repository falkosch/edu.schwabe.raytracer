#pragma once

#include "next_line.h"

#include <charconv>
#include <cmath>
#include <concepts>
#include <cstdlib>
#include <string>
#include <string_view>
#include <system_error>

namespace raytracer
{
    // Takes the number at the line's start (after blanks) off the line; false where there is none. Without
    // streams: a std::istringstream per line took 9.5 times as long for the same vertices and facets (the 49
    // meshes of data/meshes, a million lines: 1.2 s against 0.13 s).
    template <typename Number>
    [[nodiscard]] bool takeNumber(std::string_view& line, Number& number)
    {
        const auto first = line.find_first_not_of(TextBlanks);
        if (first == std::string_view::npos)
        {
            return false;
        }
        line.remove_prefix(first);
        // from_chars takes no plus sign
        if (line.size() > 1 && line[0] == '+' && line[1] != '-' && line[1] != '+')
        {
            line.remove_prefix(1);
        }

        const auto* const begin = line.data();
        const auto* const end = begin + line.size();
        auto [parsed, failure] = std::from_chars(begin, end, number);
        if constexpr (std::floating_point<Number>)
        {
            if (failure == std::errc::result_out_of_range)
            {
                // too small for the type is 0 (or what is left of it), too large is no vertex
                const auto value = std::strtod(std::string(begin, parsed).c_str(), nullptr);
                number = static_cast<Number>(value);
                failure = std::errc{};
            }
            // from_chars reads "inf" and "nan" as numbers
            if (failure == std::errc{} && !std::isfinite(number))
            {
                return false;
            }
        }
        if (failure != std::errc{})
        {
            return false;
        }
        line.remove_prefix(static_cast<std::size_t>(parsed - begin));
        return true;
    }
}
