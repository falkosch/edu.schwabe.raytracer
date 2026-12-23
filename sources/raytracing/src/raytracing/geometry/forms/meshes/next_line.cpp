#include "raytracing/geometry/forms/meshes/next_line.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    bool nextLine(std::string_view& text, std::string_view& line) noexcept
    {
        while (!text.empty())
        {
            const auto end = text.find('\n');
            line = text.substr(0, end);
            text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);

            line = line.substr(0, line.find('#'));
            const auto first = line.find_first_not_of(TextBlanks);
            if (first != std::string_view::npos)
            {
                line = line.substr(first, line.find_last_not_of(TextBlanks) - first + 1);
                return true;
            }
        }
        return false;
    }
}
