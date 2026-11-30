#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // An orthonormal frame around the unit vector normal, as the rows of a matrix (two tangents, the normal, 0):
    // frame * v takes v into the frame (dot products with the rows), v * frame back out (the rows weighed by the
    // components). Branch-free, without a normalization (Duff et al. 2017, "Building an Orthonormal Basis,
    // Revisited"): the tangents turn continuously with the normal, except across z = 0.
    MFloat4x4 tangentFrame(const Float4& normal) noexcept;
}
