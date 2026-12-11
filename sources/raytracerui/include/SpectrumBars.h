#pragma once

#include <scenemodel.h>

#include <utility>

namespace raytracerui
{
    using namespace vectorization;

    // A measured spectrum's values as the bars of its curve over the visible range (380 to 780 nm) on the screen:
    // each bar a step wide around its value's wavelength, cut at the range's ends, the first and the last reaching to
    // them (the table holds its ends' values beyond it); a table of one value one bar over all of it. Values beyond
    // the range have no bar.
    class SpectrumBars
    {
    public:
        // The bars of the table's values, the range from left over the width (screen pixels)
        SpectrumBars(const scenemodel::SpectrumTable& table, float left, float width) noexcept;

        // The bars' value indices: the first and one past the last (none for an empty table)
        [[nodiscard]] std::pair<ASizeT, ASizeT> range() const noexcept;

        // The bar at a horizontal position, the one at the end beyond the ends (a table with bars)
        [[nodiscard]] ASizeT at(float screenX) const noexcept;

        // A bar's left and right edges on the screen
        [[nodiscard]] std::pair<float, float> edges(ASizeT index) const noexcept;

        // A value's wavelength in nm
        [[nodiscard]] float wavelengthOf(ASizeT index) const noexcept;

    private:
        float first;
        float step;
        ASizeT count;
        float left;
        float width;

        // The value nearest to the wavelength, within the table
        [[nodiscard]] ASizeT nearest(float wavelength) const noexcept;

        [[nodiscard]] float screenX(float wavelength) const noexcept;
    };
}
