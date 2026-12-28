#pragma once

#include "FacetSurface.h"
#include "FacetTangents.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    // The facets' tangents as those who bake normal maps compute them, so that a map bends the normals the way it was
    // made for: MikkTSpace (Mikkelsen 2008, "Simulation of Wrinkled Surfaces Revisited"; Blender's and glTF's). A
    // facet's tangent is the direction on it in which u grows; a corner's is the mean over the facets around its
    // vertex, each one's made perpendicular to the corner's normal and weighted by the facet's angle there. Facets
    // count together where they are joined by edges whose ends agree in position, normal and texture coordinates and
    // where their texture coordinates run the same way around (a mirrored half has its own). A facet whose texture
    // coordinates cover no area has none (FacetTangents' side 0) and doesn't count for others.
    // The surfaces hold the corners' normals and texture coordinates, one per facet. The result doesn't depend on the
    // number of threads.
    [[nodiscard]] std::vector<FacetTangents> computeTangents(
        const std::vector<vectorization::Float4>& vertices, const std::vector<vectorization::UInt3>& facetIndices,
        const std::vector<FacetSurface>& surfaces
    );
}
