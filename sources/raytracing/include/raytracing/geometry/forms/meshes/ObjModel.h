#pragma once

#include "ObjFacet.h"

#include <vectorization.h>

#include <string>
#include <vector>

namespace raytracer
{
    // What an OBJ file holds: its lists, the triangles that index them and the materials it names
    struct ObjModel
    {
        // v: the positions, w = 1
        std::vector<vectorization::Float4> positions;
        // vt: (u, v, 0, 0), v = 0 at the image's bottom
        std::vector<vectorization::Float4> texCoords;
        // vn: the normals as written (any length), w = 0
        std::vector<vectorization::Float4> normals;

        // f: the faces, those of more than three corners as fans around their first corner
        std::vector<ObjFacet> facets;

        // usemtl: the names of the materials in the order of their first use
        std::vector<std::string> materials;
        // mtllib: the files that describe them, as written (beside the OBJ file)
        std::vector<std::string> libraries;
    };
}
