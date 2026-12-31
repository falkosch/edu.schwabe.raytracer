#pragma once

namespace raytracer
{
    // The outline of a generated tree's leaves, by the facets that make them
    enum class LeafShape
    {
        // Pointed at both ends and folded along its middle: 4 facets
        Oval,
        // With five points, as a maple's or an ivy's: 10 facets
        Lobed,
        // A thin triangle, a conifer's needle or a blade of grass: 1 facet
        Needle,
    };
}
