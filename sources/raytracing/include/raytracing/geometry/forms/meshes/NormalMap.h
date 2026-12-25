#pragma once

#include "TexelLevel.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A normal map of a mesh's facets of one material: an image of normals in the facets' tangent space (red along
    // u, green along v, blue out of the surface, each from -1 to 1 over a byte's range: as glTF and Blender have
    // them), by the facets' texture coordinates, repeated. Four bytes per texel (a 1k image 4 MB), and a third more
    // for its mip levels.
    class NormalMap final
    {
    public:
        // The image as loadCodedImage gives it with its alpha (4 bytes per texel: blue, green, red, alpha; the rows
        // from the bottom), and how much it bends the normals: 1 as it tells, 0 not at all
        NormalMap(ASizeT width, ASizeT height, std::vector<unsigned char> bgra, Float strength);

        // The normal in tangent space at the texture coordinates (u and v in x and y), between the texels around
        // them: x along u, y along v (both times the strength), z out of the surface, w 0; not normalized
        [[nodiscard]] Float4 sample(const Float4& texCoords) const noexcept;

        // The mean of the normals over half a footprint around the coordinates (the footprint as
        // HDRImage::sampleFiltered takes it), as sample gives a point's, but w 1; 0 where half the footprint is at most
        // a texel: the point's normal is as good there. Half of it: the means of the levels' texels reach over more
        // than a footprint, and by all of it a full render lost detail of the map that its sub-samples resolve (the
        // error of the pixels with normal maps 2.0 of 255 for 1.7 without, by half of it 1.7; a preview's 5.2 to 4.2
        // either way). What the mean leaves out, the normals' variance, isn't counted as roughness (Toksvig 2005,
        // Olano and Baker 2010): it made no surface better in these measurements, lacquered ones worse
        [[nodiscard]] Float4 sampleFiltered(const Float4& texCoords, const Float4& footprint) const noexcept;

        // The smooth normal of a hit, bent as the map tells there. alongU and alongV: the directions on the facet
        // in which u and v grow (of any length); flatNormal: the facet's. The tangents are the facet's, made
        // perpendicular to the smooth normal (not the vertices' averaged ones a baker may have used: the same on a
        // flat surface, close to them on a curved one). The normal as it was where the facet's texture coordinates
        // tell no direction, and where the bent one would point to the facet's other side.
        [[nodiscard]] Float4 bend(
            const Float4& normal, const Float4& flatNormal, const Float4& alongU, const Float4& alongV,
            const Float4& texCoords
        ) const noexcept;

        // The same by the normal in tangent space, sample's or sampleFiltered's
        [[nodiscard]] static Float4 bendBy(
            const Float4& mapped, const Float4& normal, const Float4& flatNormal, const Float4& alongU,
            const Float4& alongV
        ) noexcept;

    private:
        // the image and its mip levels, each texel of a level the mean of the normals it covers
        std::vector<TexelLevel> levels;
        // from the bytes' sums to the normal: 2 / 255 (x and y times the strength) and -1 (x and y times it)
        Float4 scale;
        Float4 offset;
        std::vector<unsigned char> texels;

        // The normal between a level's texels around the point
        [[nodiscard]] Float4 sampleLevel(const TexelLevel& level, const Float4& texCoords) const noexcept;
    };
}
