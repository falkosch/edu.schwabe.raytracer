#pragma once

#include <vectorization.h>

#include <string>
#include <string_view>
#include <vector>

namespace raytracer
{
    // Reads the text of an OFF file of triangles: the line "OFF" (the lines before it are skipped), the numbers of
    // vertices and facets, a line per vertex (x y z) and a line per facet (3 and the indices of its vertices). Empty
    // lines and comments (from a # to the line's end) are skipped, what follows a line's numbers (colours) is ignored.
    // False, with the reason in error and both lists empty, where the text ends early, a number doesn't read, a
    // facet isn't a triangle or names a vertex that isn't there.
    [[nodiscard]] bool parseOFF(
        std::string_view text, std::vector<vectorization::Float4>& vertices,
        std::vector<vectorization::UInt3>& facetIndices, std::string& error
    );
}
