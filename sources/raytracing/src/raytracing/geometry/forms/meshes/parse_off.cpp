#include "raytracing/geometry/forms/meshes/parse_off.h"
#include "../../../../stdafx.h"

#include <charconv>
#include <cmath>
#include <concepts>
#include <cstdlib>
#include <system_error>

namespace raytracer
{
    namespace
    {
        constexpr std::string_view Blanks = " \t\r";

        // Takes the next line that holds more than blanks and a comment off the text, without them; false at the
        // text's end
        [[nodiscard]] bool nextLine(std::string_view& text, std::string_view& line) noexcept
        {
            while (!text.empty())
            {
                const auto end = text.find('\n');
                line = text.substr(0, end);
                text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);

                line = line.substr(0, line.find('#'));
                const auto first = line.find_first_not_of(Blanks);
                if (first != std::string_view::npos)
                {
                    line = line.substr(first, line.find_last_not_of(Blanks) - first + 1);
                    return true;
                }
            }
            return false;
        }

        // Takes the number at the line's start (after blanks) off the line; false where there is none. Without
        // streams: a std::istringstream per line took 9.5 times as long for the same vertices and facets (the 49
        // meshes of data/meshes, a million lines: 1.2 s against 0.13 s).
        template <typename Number>
        [[nodiscard]] bool takeNumber(std::string_view& line, Number& number)
        {
            const auto first = line.find_first_not_of(Blanks);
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

    bool parseOFF(
        std::string_view text, std::vector<Float4>& vertices, std::vector<UInt3>& facetIndices, std::string& error
    )
    {
        vertices.clear();
        facetIndices.clear();
        const auto fail = [&vertices, &facetIndices, &error](std::string reason)
        {
            vertices.clear();
            facetIndices.clear();
            error = std::move(reason);
            return false;
        };

        std::string_view line;
        auto header = false;
        while (!header && nextLine(text, line))
        {
            header = line == "OFF";
        }
        if (!header)
        {
            return fail("it has no line OFF");
        }

        auto vertexCount = Zero<ASizeT>();
        auto facetCount = Zero<ASizeT>();
        if (!nextLine(text, line) || !takeNumber(line, vertexCount) || !takeNumber(line, facetCount))
        {
            return fail("its numbers of vertices and facets don't read");
        }
        if (vertexCount == Zero<ASizeT>() || facetCount == Zero<ASizeT>())
        {
            return fail("it has no vertices or no facets");
        }
        // a line per vertex and facet, each of five characters or more ("0 0 0"): no room for more of them
        constexpr ASizeT LeastLineLength = 5;
        if (vertexCount > text.size() / LeastLineLength || facetCount > text.size() / LeastLineLength)
        {
            return fail(
                "it names " + std::to_string(vertexCount) + " vertices and " + std::to_string(facetCount)
                + " facets, more than it holds"
            );
        }

        vertices.resize(vertexCount);
        for (auto index = Zero<ASizeT>(); index < vertexCount; ++index)
        {
            if (!nextLine(text, line))
            {
                return fail(
                    "it ends after " + std::to_string(index) + " of " + std::to_string(vertexCount) + " vertices"
                );
            }
            auto x = Zero<Float>();
            auto y = Zero<Float>();
            auto z = Zero<Float>();
            if (!takeNumber(line, x) || !takeNumber(line, y) || !takeNumber(line, z))
            {
                return fail("its vertex " + std::to_string(index) + " doesn't read");
            }
            vertices[index] = Float4{x, y, z, One<Float>()};
        }

        facetIndices.resize(facetCount);
        for (auto index = Zero<ASizeT>(); index < facetCount; ++index)
        {
            if (!nextLine(text, line))
            {
                return fail("it ends after " + std::to_string(index) + " of " + std::to_string(facetCount) + " facets");
            }
            auto corners = Zero<ASizeT>();
            if (!takeNumber(line, corners) || corners != 3)
            {
                return fail("its facet " + std::to_string(index) + " isn't a triangle");
            }
            auto v0 = Zero<UInt>();
            auto v1 = Zero<UInt>();
            auto v2 = Zero<UInt>();
            if (!takeNumber(line, v0) || !takeNumber(line, v1) || !takeNumber(line, v2))
            {
                return fail("its facet " + std::to_string(index) + " doesn't read");
            }
            if (v0 >= vertexCount || v1 >= vertexCount || v2 >= vertexCount)
            {
                return fail("its facet " + std::to_string(index) + " names a vertex that isn't there");
            }
            facetIndices[index] = UInt3{v0, v1, v2};
        }
        return true;
    }
}
