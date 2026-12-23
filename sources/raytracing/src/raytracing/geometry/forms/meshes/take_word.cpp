#include "raytracing/geometry/forms/meshes/take_word.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/next_line.h"

namespace raytracer
{
    std::string_view takeWord(std::string_view& line) noexcept
    {
        const auto first = line.find_first_not_of(TextBlanks);
        if (first == std::string_view::npos)
        {
            line = {};
            return {};
        }
        line.remove_prefix(first);
        const auto end = line.find_first_of(TextBlanks);
        const auto word = line.substr(0, end);
        line.remove_prefix(end == std::string_view::npos ? line.size() : end);
        return word;
    }

    std::string_view restOfLine(const std::string_view line) noexcept
    {
        const auto first = line.find_first_not_of(TextBlanks);
        return first == std::string_view::npos
                   ? std::string_view{}
                   : line.substr(first, line.find_last_not_of(TextBlanks) - first + 1);
    }
}
