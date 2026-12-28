#include "raytracing/shading/color/rgb_luminance.h"

namespace raytracer::color
{
    Float rgbLuminance(const Float4& rgb) noexcept
    {
        const Float4 weights(
            static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722), Zero<Float>()
        );
        return dot3(rgb, weights);
    }
}
