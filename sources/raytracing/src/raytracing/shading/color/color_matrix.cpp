#include "raytracing/shading/color/color_matrix.h"

namespace raytracer::color
{
    MFloat4x4 colorMatrix(const Float_64 (&coefficients)[9]) noexcept
    {
        const auto row = [&coefficients](const ASizeT first)
        {
            return Float4(
                static_cast<Float>(coefficients[first]), static_cast<Float>(coefficients[first + 1]),
                static_cast<Float>(coefficients[first + 2]), Zero<Float>()
            );
        };
        return MFloat4x4{row(0), row(3), row(6), OneW<Float4>()};
    }
}
