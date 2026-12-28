#include "GltfTexturePlacement.h"

#include <cmath>

namespace raytracer
{
    using namespace vectorization;

    Float4 GltfTexturePlacement::place(const Float4& texCoords) const noexcept
    {
        const auto u = static_cast<double>(x(texCoords)) * scaleU;
        const auto v = static_cast<double>(y(texCoords)) * scaleV;
        const auto sine = std::sin(rotation);
        const auto cosine = std::cos(rotation);
        // the extension's matrix: its columns are (cos, sin) and (-sin, cos)
        return Float4(
            static_cast<Float>(cosine * u - sine * v + offsetU),
            static_cast<Float>(1.0 - (sine * u + cosine * v + offsetV)), Zero<Float>(), Zero<Float>()
        );
    }
}
