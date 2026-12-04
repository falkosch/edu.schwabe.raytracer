#pragma once

#include <span>
#include <string>

namespace raytracerui
{
    // Starts a row of the current property table (two columns: the label, the value): the label in the first column,
    // with the help as its tooltip, and the second column ready for the value's widgets, the next one as wide as the
    // column. The widgets take hidden labels ("##...").
    void propertyRow(const char* label, const std::string& help = {});

    // The width of a combo that shows the longest of the names, at most the room left on the line
    [[nodiscard]] float comboWidth(std::span<const char* const> names);
    [[nodiscard]] float comboWidth(std::span<const std::string> names);

    // Before an item of the width: on the line of the last item where it fits before the right edge of the column (or
    // window), else on the next line
    void sameLineIfFits(float width);

    // The widths of a button and a checkbox with the label
    [[nodiscard]] float buttonWidth(const char* label);
    [[nodiscard]] float checkboxWidth(const char* label);

    // Shows the text as the last item's tooltip while it is hovered
    void tooltip(const std::string& text);
}
