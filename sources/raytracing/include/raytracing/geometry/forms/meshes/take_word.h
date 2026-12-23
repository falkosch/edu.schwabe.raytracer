#pragma once

#include <string_view>

namespace raytracer
{
    // Takes the word at the line's start (after blanks, up to the next blank) off the line; empty at its end
    [[nodiscard]] std::string_view takeWord(std::string_view& line) noexcept;

    // What is left of the line without the blanks around it: a name that may hold blanks
    [[nodiscard]] std::string_view restOfLine(std::string_view line) noexcept;
}
