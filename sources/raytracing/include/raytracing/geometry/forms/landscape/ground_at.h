#pragma once

#include "../meshes/Mesh.h"

#include <vectorization.h>

#include <optional>
#include <utility>

namespace raytracer
{
    // The ground of a landscape under a point: its height and how level it is there (the normal's y), none past its
    // edge
    [[nodiscard]] std::optional<std::pair<vectorization::Float, vectorization::Float>>
    groundAt(const Mesh& ground, vectorization::Float x, vectorization::Float z) noexcept;
}
