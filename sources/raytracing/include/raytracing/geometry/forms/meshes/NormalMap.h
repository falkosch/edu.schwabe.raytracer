#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A normal map of a mesh's facets of one material: an image of normals in the facets' tangent space (red along
    // u, green along v, blue out of the surface, each from -1 to 1 over a byte's range: as glTF and Blender have
    // them), by the facets' texture coordinates, repeated. Four bytes per texel (a 1k image 4 MB).
    class NormalMap final
    {
    public:
        // The image as loadCodedImage gives it with its alpha (4 bytes per texel: blue, green, red, alpha; the rows
        // from the bottom), and how much it bends the normals: 1 as it tells, 0 not at all
        NormalMap(ASizeT width, ASizeT height, std::vector<unsigned char> bgra, Float strength);

        // The normal in tangent space at the texture coordinates (u and v in x and y), between the texels around
        // them: x along u, y along v (both times the strength), z out of the surface, w 0; not normalized
        [[nodiscard]] Float4 sample(const Float4& texCoords) const noexcept;

        // The smooth normal of a hit, bent as the map tells there. alongU and alongV: the directions on the facet
        // in which u and v grow (of any length); flatNormal: the facet's. The tangents are the facet's, made
        // perpendicular to the smooth normal (not the vertices' averaged ones a baker may have used: the same on a
        // flat surface, close to them on a curved one). The normal as it was where the facet's texture coordinates
        // tell no direction, and where the bent one would point to the facet's other side.
        [[nodiscard]] Float4 bend(
            const Float4& normal, const Float4& flatNormal, const Float4& alongU, const Float4& alongV,
            const Float4& texCoords
        ) const noexcept;

    private:
        // width, height, width, height
        Float4 resolutionf;
        Int4 resolutioni;
        // from the bytes' sums to the normal: 2 / 255 (x and y times the strength) and -1 (x and y times it)
        Float4 scale;
        Float4 offset;
        std::vector<unsigned char> texels;
    };
}
