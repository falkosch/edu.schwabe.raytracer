#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The cells of a landscape's grid that pits reach (digPits), in facets of their own, as fine as the pits need them
    struct DugGround
    {
        // The points between the grid's, w 1
        std::vector<Float4> points;
        // The facets that take the place of these cells' two each, counterclockwise from above. Their corners are the
        // grid's points, row after row without the stride's padding, and then those above
        std::vector<UInt3> facets;
        // Per facet, whether it shows bare earth
        std::vector<bool> bare;
        // The cells that they replace, by row * cells per row + column, in ascending order
        std::vector<UInt_32> cells;

        // The lowest of its points, infinite without any
        [[nodiscard]] Float lowest() const noexcept;
    };
}
