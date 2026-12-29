#include "raytracing/shading/spectral/WavelengthRange.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    Float WavelengthRange::last() const noexcept
    {
        return first + width;
    }

    Float WavelengthRange::step() const noexcept
    {
        return width / static_cast<Float>(SPECTRAL_SAMPLES);
    }

    bool WavelengthRange::isVisible() const noexcept
    {
        return first == LAMBDA_MIN && width == LAMBDA_RANGE;
    }

    bool WavelengthRange::isThermal() const noexcept
    {
        return first >= static_cast<Float>(3000);
    }

    Float WavelengthRange::heroAt(const Float share) const noexcept
    {
        return first + (isThermal() ? Half<Float>() : share) * step();
    }

    // (modulo() rounds: a wavelength just below the range's start can come out at its end, and one next to a multiple
    // of the width just outside of it: such results are folded back)
    Float8 wavelengthsAt(const Float heroLambda, const WavelengthRange& range) noexcept
    {
        const auto lanes = Float8(
            Zero<Float>(), One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(4),
            static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
        );
        const auto first = Float8(range.first);
        const auto last = Float8(range.last());
        const auto width = Float8(range.width);
        const auto raw = Float8(heroLambda) + lanes * Float8(range.step()) - first;
        const auto wrapped = modulo(raw, width) + first;
        const auto belowLast = select(wrapped >= last, wrapped - width, wrapped);
        return select(belowLast < first, belowLast + width, belowLast);
    }
}
