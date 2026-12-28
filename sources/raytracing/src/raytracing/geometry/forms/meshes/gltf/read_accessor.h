#pragma once

#include "GltfFile.h"

#include <vectorization.h>

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace raytracer
{
    // The elements of an accessor of one of the types ("VEC2", "VEC3", "VEC4"), a vector each, the components it
    // doesn't have 0: of any component type, normalized integers as the shares they stand for, the sparse ones in their
    // places. False, with the reason, where it isn't there, is of another type or reaches beyond its data
    [[nodiscard]] bool readVectors(
        GltfFile& gltf, vectorization::ASizeT accessor, std::initializer_list<std::string_view> types,
        std::vector<vectorization::Float4>& vectors, std::string& error
    );

    // The elements of an accessor of unsigned whole numbers, a scalar each (a primitive's indices)
    [[nodiscard]] bool readIndices(
        GltfFile& gltf, vectorization::ASizeT accessor, std::vector<std::uint32_t>& indices, std::string& error
    );
}
