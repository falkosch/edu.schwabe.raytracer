#pragma once

#include <string_view>

namespace raytracer
{
    // What separates the numbers and words of a text file's line
    inline constexpr std::string_view TextBlanks = " \t\r";

    // Takes the next line that holds more than blanks and a comment (from a # to the line's end) off the text,
    // without them; false at the text's end
    [[nodiscard]] bool nextLine(std::string_view& text, std::string_view& line) noexcept;
}
