#include "raytracing/shading/spectral/invisible_share.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    // From 0 at the start to 1 at the end, level at both
    static Float8 smoothStep(const Float8& wavelengths, const Float start, const Float end) noexcept
    {
        const auto share =
            clamp((wavelengths - Float8(start)) / Float8(end - start), Zero<Float8>(), One<Float8>());
        return share * share * (Float8(static_cast<Float>(3)) - Two<Float8>() * share);
    }

    Float8 nearInfraredShare(const Float8& wavelengths) noexcept
    {
        return smoothStep(wavelengths, static_cast<Float>(680), static_cast<Float>(750));
    }

    Float8 ultravioletShare(const Float8& wavelengths) noexcept
    {
        return smoothStep(wavelengths, static_cast<Float>(420), static_cast<Float>(380));
    }
}
