#include "raytracing/shading/spectral/wavelengths.h"

#include "raytracing/shading/spectral/WavelengthRange.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    // modulo() rounds: a wavelength just below LAMBDA_MIN can come out at LAMBDA_MAX, and one next to a multiple of the
    // range just outside of it. Fold such results back into [LAMBDA_MIN, LAMBDA_MAX).
    Float wrapToVisible(const Float lambda) noexcept
    {
        const auto wrapped = LAMBDA_MIN + modulo(lambda - LAMBDA_MIN, LAMBDA_RANGE);
        if (wrapped >= LAMBDA_MAX)
            return wrapped - LAMBDA_RANGE;
        if (wrapped < LAMBDA_MIN)
            return wrapped + LAMBDA_RANGE;
        return wrapped;
    }

    Float8 wavelengthsAt(const Float heroLambda) noexcept
    {
        return wavelengthsAt(heroLambda, WavelengthRange());
    }
}
