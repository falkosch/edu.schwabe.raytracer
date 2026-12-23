#pragma once

#include <vectorization.h>

#include <array>
#include <limits>

namespace raytracer
{
    // A triangle of an OBJ file: what its three corners name in the file's lists, counterclockwise seen from outside
    struct ObjFacet
    {
        // A corner without texture coordinates or without a normal
        static constexpr auto None = std::numeric_limits<vectorization::UInt>::max();

        std::array<vectorization::UInt, 3> positions{};
        std::array<vectorization::UInt, 3> texCoords{None, None, None};
        std::array<vectorization::UInt, 3> normals{None, None, None};

        // The material of the usemtl statement before it: 0 without one, i the i-th of ObjModel::materials
        vectorization::UInt_32 material{};

        // The smoothing group of the s statement before it, 0 without one or after "s off": where the corners have
        // no normals, facets of one group share theirs along the edges between them
        vectorization::UInt_32 smoothingGroup{};
    };
}
