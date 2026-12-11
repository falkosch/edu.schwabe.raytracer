#include "raytracing/shading/spectral/spectrum.h"

#include "raytracing/shading/spectral/RGBUpsampling.h"

#include "raytracing/shading/spectral/wavelengths.h"
#include "raytracing/common/RGBS.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    Spectrum Spectrum::zero() noexcept
    {
        return Spectrum{Zero<Float8>()};
    }

    Spectrum Spectrum::constant(const Float c) noexcept
    {
        return Spectrum{Float8(c)};
    }

    Spectrum monochromatic(const Float heroLambda, const Float targetLambda, const Float intensity) noexcept
    {
        const auto wavelengths = wavelengthsAt(heroLambda);
        const auto halfBin = Float8(DELTA_LAMBDA * Half<Float>());
        const auto dist = abs(wavelengths - Float8(targetLambda));
        const auto mask = dist < halfBin;
        return Spectrum{select(mask, Float8(intensity), Zero<Float8>())};
    }

    Spectrum fromRGB(const Float heroLambda, const Float4& rgb) noexcept
    {
        return fromRGB(wavelengthsAt(heroLambda), rgb);
    }

    Spectrum fromRGB(const Float8& wavelengths, const Float4& rgb) noexcept
    {
        return Spectrum{rgbToIlluminant(rgb, upsamplingAt(wavelengths))};
    }

    Spectrum fromRGBS(const Float heroLambda, const RGBS& rgb) noexcept
    {
        return fromRGB(heroLambda, rgb.value);
    }

    Float spectralMax(const SpectralVector& v) noexcept
    {
        return x1(maxv(v));
    }

    Float spectralMax(const Spectrum& s) noexcept
    {
        return spectralMax(s.data);
    }

    Spectrum limitPeak(const Spectrum& s, const Float limit) noexcept
    {
        // A branch, not a select: the select takes the division for every ray, also for those it doesn't limit (1.4 to
        // 2.0 ns against 0.6 to 0.9 ns without a clamp, 1.6 to 2.1 ns against 1.2 to 1.7 ns with one;
        // .backlog/DONE/simd-scalar-style-cleanups.md)
        const auto peak = spectralMax(s);
        return limit > Zero<Float>() && peak > limit ? s * (limit / peak) : s;
    }

    Spectrum limitPeak(const Spectrum& s, const Spectrum& weights, const Float limit) noexcept
    {
        // a branch, as above
        const auto peak = spectralMax(s * weights.data);
        return limit > Zero<Float>() && peak > limit ? s * (limit / peak) : s;
    }

    Spectrum shiftWavelengths(const Spectrum& s, const Float steps) noexcept
    {
        // the lanes a step further in the shift's direction, permuted across the halves; the last lane that way is
        // its own neighbour
        const auto lower = lowerHalf(s.data);
        const auto upper = upperHalf(s.data);
        const auto above = Float8(
            blend<false, false, false, true>(yzwx(lower), xxxx(upper)),
            swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(upper)
        );
        const auto below = Float8(
            swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::Y, VectorIndices::Z>(lower),
            blend<true, false, false, false>(wxyz(upper), wwww(lower))
        );
        const auto shift = Float8(steps);
        const auto neighbours = select(shift >= Zero<Float8>(), above, below);
        return Spectrum{multiplyAdd(neighbours - s.data, abs(shift), s.data)};
    }

    SpectralVector spectralExp(const SpectralVector& v) noexcept
    {
        return exp(v);
    }

    Spectrum spectralMix(const Spectrum& a, const Spectrum& b, const SpectralVector& factor) noexcept
    {
        return Spectrum{mix(a.data, b.data, factor)};
    }

    Spectrum operator+(const Spectrum& a, const Spectrum& b) noexcept
    {
        return Spectrum{a.data + b.data};
    }

    Spectrum operator-(const Spectrum& a, const Spectrum& b) noexcept
    {
        return Spectrum{a.data - b.data};
    }

    Spectrum operator-(const Spectrum& a) noexcept
    {
        return Spectrum{-a.data};
    }

    Spectrum operator*(const Spectrum& a, const Spectrum& b) noexcept
    {
        return Spectrum{a.data * b.data};
    }

    Spectrum operator*(const Spectrum& a, const SpectralVector& weights) noexcept
    {
        return Spectrum{a.data * weights};
    }

    Spectrum operator*(const Spectrum& a, const Float scalar) noexcept
    {
        return Spectrum{a.data * scalar};
    }

    Spectrum operator*(const Float scalar, const Spectrum& a) noexcept
    {
        return a * scalar;
    }

    Spectrum& operator+=(Spectrum& a, const Spectrum& b) noexcept
    {
        a.data = a.data + b.data;
        return a;
    }

    Spectrum& operator*=(Spectrum& a, const Spectrum& b) noexcept
    {
        a.data = a.data * b.data;
        return a;
    }

    Spectrum& operator*=(Spectrum& a, const Float scalar) noexcept
    {
        a.data = a.data * scalar;
        return a;
    }
}
